#include "engine/smaa_manager.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_source.hpp"
#include "engine/smaa_lookup_textures.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"
#include "engine/time_service.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace engine {
namespace {
constexpr std::uint32_t BUILD_STEP_WAIT = 0x15;

constexpr std::int32_t INPUT_TEXTURE_SLOT = 0x2f;
constexpr std::int32_t SECOND_INPUT_TEXTURE_SLOT = 0x30;
constexpr std::int32_t THIRD_INPUT_TEXTURE_SLOT = 0x31;
constexpr auto full_screen_draw_flags = DynamicVertexFlag::position | DynamicVertexFlag::first_texcoord_two;
constexpr std::uint8_t BLEND_WEIGHT_SHADER_TYPE_COUNT = 7;
constexpr std::size_t TEMPORAL_HISTORY_INDEX_OFFSET = 1;

void set_target(RendererContext* context, FrameBuffer* frame_buffer, gui::Rect const* viewport) {
    RenderTargetClear const clear_buffers{};
    context->set_render_target(frame_buffer, viewport, &clear_buffers);
}

void clear_target(RendererContext* context, ClearBuffer buffers) {
    context->clear(&buffers, 0, 0);
}

SmaaBuildState next_build_state(SmaaBuildState state) {
    return static_cast<SmaaBuildState>(static_cast<std::uint8_t>(state) + 1);
}
}

SMAAManager::SMAAManager(bool use_temporal_history) : temporal_history(use_temporal_history) {
    history_weight_by_frame_rate.set_key(60.0f, 0.9f);
    history_weight_by_frame_rate.set_key(30.0f, 0.5f);
    history_weight_by_frame_rate.set_key(10.0f, 0.1f);
    update_timer.reset(new gui::MethodFunctionGuiTimerCallback<SMAAManager>(this, &SMAAManager::update));
    gui::register_timer(update_timer.get());
}

void SMAAManager::reset() {
    size = {};
    last_update_time = 0;
    requested_size = {};
    requested_mode = SmaaBuildState::idle;
    lookup_textures.reset();
    for (auto& texture : edge_textures) {
        texture.reset();
    }
    depth_buffer.reset();
    for (auto& frame_buffer : edge_frame_buffers) {
        frame_buffer.reset();
    }
    for (auto const index : {1, 4, 5, 6, 7, 8, 9, 10, 2}) {
        programs[static_cast<std::size_t>(index)].reset();
    }
    forward_buffer_program.reset();
    programs[NEIGHBORHOOD_BLENDING_EMISSION_PROGRAM_INDEX].reset();
    programs[COPY_EMISSION_PROGRAM_INDEX].reset();
    has_edge_textures = false;
    has_render_buffers = false;
}

SMAAManager::~SMAAManager() {
    gui::unregister_timer(update_timer.get());
}

void SMAAManager::complete_requested_mode() {
    if (requested_mode == SmaaBuildState::idle) {
        return;
    }
    auto const previous_forced_flag = forced_flag;
    forced_flag = true;
    while (requested_mode != SmaaBuildState::ready) {
        update(0);
        if (requested_mode == SmaaBuildState::idle) {
            break;
        }
    }
    forced_flag = previous_forced_flag;
}

void SMAAManager::update(std::uint32_t time) {
    auto const ready = [&](std::uint32_t wait) { return forced_flag || time - last_update_time >= wait; };
    auto const advance = [&] {
        last_update_time = static_cast<std::uint32_t>(engine::System::milliseconds());
        requested_mode = next_build_state(requested_mode);
    };
    auto const finish_step = [&](bool created) {
        if (!created) {
            reset();
            return;
        }
        advance();
    };
    switch (requested_mode) {
    case SmaaBuildState::wait_renderer_idle: {
        auto* const renderer = Renderer::instance();
        if (renderer == nullptr) {
            return;
        }
        if (renderer->get_boolean(RendererBoolean::busy)) {
            return;
        }
        advance();
        return;
    }
    case SmaaBuildState::acquire_lookup_textures: {
        if (!ready(0x12d)) {
            return;
        }
        JobState job;
        if (lookup_textures == nullptr) {
            lookup_textures = acquire_smaa_lookup_textures(job);
            if (lookup_textures == nullptr) {
                reset();
                return;
            }
        }
        last_update_time = time;
        requested_mode = next_build_state(requested_mode);
        return;
    }
    case SmaaBuildState::create_edge_texture:
        if (!ready(BUILD_STEP_WAIT)) {
            return;
        }
        if (!create_edge_texture()) {
            reset();
            return;
        }
        advance();
        has_edge_textures = true;
        return;
    case SmaaBuildState::create_render_buffers:
        if (!ready(BUILD_STEP_WAIT)) {
            return;
        }
        if (!create_render_buffers()) {
            reset();
            return;
        }
        advance();
        has_render_buffers = true;
        return;
    case SmaaBuildState::create_edge_detection_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_edge_detection_program());
        }
        return;
    case SmaaBuildState::create_blending_weight_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_blending_weight_program());
        }
        return;
    case SmaaBuildState::create_neighborhood_blending_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_neighborhood_blending_program(false));
        }
        return;
    case SmaaBuildState::create_neighborhood_blending_emission_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_neighborhood_blending_program(true));
        }
        return;
    case SmaaBuildState::create_forward_buffer_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_forward_buffer_program());
        }
        return;
    case SmaaBuildState::create_copy_emission_program:
        if (ready(BUILD_STEP_WAIT)) {
            finish_step(create_copy_emission_program());
        }
        return;
    case SmaaBuildState::finish:
        requested_mode = SmaaBuildState::ready;
        size = requested_size;
        renderer_listener()->on_message(RendererMessage::redraw_request, nullptr);
        return;
    default:
        return;
    }
}

void SMAAManager::copy_emission_pass(RendererContext* context, MainView* view, gui::Rect const* viewport, float exposure) {
    context->insert_marker("SMAA CopyEmission Pass");
    set_target(context, edge_frame_buffers[1].get(), viewport);
    auto const draw_flags = full_screen_draw_flags;
    auto* const draw = begin_dynamic_draw(context, programs[COPY_EMISSION_PROGRAM_INDEX].get(), &draw_flags);
    auto& parameter = mutable_program_environment_parameters()[0];
    parameter = {.x = exposure, .y = 0, .z = 0, .w = 0};
    set_global_texture(INPUT_TEXTURE_SLOT, view->scene_color_texture);
    draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(draw);
    release_global_textures(INPUT_TEXTURE_SLOT, 1);
}

void SMAAManager::edge_detection_pass(RendererContext* context, gui::Rect const* viewport) {
    context->insert_marker("SMAA LumaEdge Detection");
    set_target(context, edge_frame_buffers[0].get(), viewport);
    auto const draw_flags = full_screen_draw_flags;
    auto* const draw = begin_dynamic_draw(context, programs[EDGE_DETECTION_PROGRAM_INDEX].get(), &draw_flags);
    clear_target(context, ClearBuffer::color | ClearBuffer::depth | ClearBuffer::stencil);
    set_global_texture(INPUT_TEXTURE_SLOT, edge_textures[1]);
    draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(draw);
    release_global_textures(INPUT_TEXTURE_SLOT, 1);
}

void SMAAManager::blending_weight_pass(RendererContext* context, gui::Rect const* viewport, std::uint8_t blend_weight_shader_type) {
    context->insert_marker("SMAA BlendingWeightCalculation");
    set_target(context, edge_frame_buffers[1].get(), viewport);
    ASSERT(blend_weight_shader_type < BLEND_WEIGHT_SHADER_TYPE_COUNT);
    auto const draw_flags = full_screen_draw_flags;
    auto* const draw = begin_dynamic_draw(context, programs[BLENDING_WEIGHT_PROGRAM_FIRST_INDEX + blend_weight_shader_type].get(), &draw_flags);
    clear_target(context, ClearBuffer::color);
    set_global_texture(INPUT_TEXTURE_SLOT, edge_textures[0]);
    set_global_texture(SECOND_INPUT_TEXTURE_SLOT, lookup_textures->area_texture);
    set_global_texture(THIRD_INPUT_TEXTURE_SLOT, lookup_textures->search_texture);
    draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(draw);
    release_global_textures(INPUT_TEXTURE_SLOT, 3);
}

void SMAAManager::neighborhood_blending_emission_pass(RendererContext* context, MainView* view, gui::Rect const* viewport) {
    auto const raw_index = static_cast<std::int8_t>(view->temporal_emission_indices[0]);
    ASSERT(raw_index >= 0);
    auto& target = view->temporal_emission_targets[static_cast<std::uint8_t>(raw_index)];
    auto* const frame_buffer = target.frame_buffer.get();
    ASSERT(frame_buffer != nullptr);
    target.contents_defined = true;
    context->insert_marker("SMAA NeighborhoodBlendingEmissionBuf");
    set_target(context, frame_buffer, viewport);
    auto const draw_flags = full_screen_draw_flags;
    auto* const draw = begin_dynamic_draw(context, programs[NEIGHBORHOOD_BLENDING_EMISSION_PROGRAM_INDEX].get(), &draw_flags);
    set_global_texture(INPUT_TEXTURE_SLOT, view->scene_color_texture);
    set_global_texture(SECOND_INPUT_TEXTURE_SLOT, edge_textures[1]);
    draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(draw);
    release_global_textures(INPUT_TEXTURE_SLOT, 2);
}

void SMAAManager::resolve_temporal_pass(RendererContext* context, MainView* view, ViewState* view_state, bool subpixel_morphological, float scale) {
    auto const eye = view_state->eye_index;
    ASSERT(eye < 2);
    auto const view_size = view->size;
    auto const* const viewport = &view_state->viewport;
    auto const clear_color_only = RenderTargetClear::color;
    context->set_render_target(view->forward_frame_buffer.get(), viewport, &clear_color_only);
    auto const* const time = &engine_time();
    float frame_rate_scale = 0.0f;
    float history_weight = 0.5f;
    auto skip_history = false;
    double duration = 0x1.111112p-6;
    if (time->mode == TimeServiceMode::running) {
        duration = time->frame_duration;
        skip_history = !(duration > 0);
    }
    if (!skip_history) {
        auto frame_rate = static_cast<float>(1.0 / duration);
        frame_rate = std::isnan(frame_rate) ? 1000.0f : frame_rate;
        frame_rate_scale = frame_rate / 60.0f;
        if (subpixel_morphological) {
            history_weight = history_weight_by_frame_rate.evaluate(frame_rate);
        }
    }
    auto const current_index = static_cast<std::int8_t>(view->temporal_emission_indices[0]);
    auto& current_target = view->temporal_emission_targets[current_index];
    ASSERT(current_target.texture != nullptr);
    auto const history_index = TEMPORAL_HISTORY_INDEX_OFFSET + (eye == 1 ? 1 : 0);
    ASSERT(static_cast<std::int8_t>(view->temporal_emission_indices[history_index]) >= 0);
    if (!current_target.contents_defined) {
        log_warning("CUR UNDEFINED!\n");
    }
    auto& previous_target = view->temporal_emission_targets[static_cast<std::int8_t>(view->temporal_emission_indices[history_index])];
    auto const previous_defined = previous_target.contents_defined;
    auto& resolve_source = previous_defined ? previous_target : current_target;
    ASSERT(resolve_source.texture != nullptr);
    history_weight = previous_defined ? history_weight : 0.0f;
    auto const draw_flags = full_screen_draw_flags;
    auto* const draw = begin_dynamic_draw(context, forward_buffer_program.get(), &draw_flags);
    auto* const parameters = mutable_program_environment_parameters().data();
    parameters[0] = {.x = 1.0f / static_cast<float>(view_size.width),
                     .y = 1.0f / static_cast<float>(view_size.height),
                     .z = static_cast<float>(viewport->width),
                     .w = static_cast<float>(viewport->height)};
    parameters[1] = {.x = history_weight, .y = frame_rate_scale * scale, .z = 0, .w = 0};
    set_global_texture(INPUT_TEXTURE_SLOT, current_target.texture);
    set_global_texture(SECOND_INPUT_TEXTURE_SLOT, resolve_source.texture);
    set_global_texture(THIRD_INPUT_TEXTURE_SLOT, view->motion_vector_texture);
    draw->draw_fullscreen_triangle(viewport->size(), size, viewport);
    end_dynamic_draw(draw);
    release_global_textures(INPUT_TEXTURE_SLOT, 3);
    if (subpixel_morphological) {
        auto& history_target = view->temporal_emission_targets[static_cast<std::int8_t>(view->temporal_emission_indices[history_index])];
        std::array<std::int32_t, 2> const origin = {};
        std::array<std::int32_t, 2> const destination = {};
        std::array<std::int32_t, 2> const extent = {view_size.width, view_size.height};
        context->blit(view->forward_frame_buffer.get(), history_target.frame_buffer.get(), &origin, &extent, &destination);
    } else {
        std::swap(view->temporal_emission_indices[0], view->temporal_emission_indices[history_index]);
    }
    view->temporal_emission_targets[static_cast<std::int8_t>(view->temporal_emission_indices[history_index])].contents_defined = true;
}

namespace {
constexpr std::int32_t NO_SLOT = -1;

constexpr std::int32_t POSITION_COMPONENTS = 4;

constexpr std::int32_t TEXTURE_COORDINATE_COMPONENTS = 2;

constexpr TextureFlag edge_texture_flags = clamped_texture_flags;

constexpr std::size_t DESCRIPTION_BUFFER_SIZE = 0x100;

constexpr std::int32_t EDGE_OFFSET_COUNT = 3;

constexpr std::int32_t NEIGHBORHOOD_OFFSET_COUNT = 2;

constexpr std::array<char const*, BLENDING_WEIGHT_PROGRAM_COUNT - 1> SUBSAMPLE_INDICES = {
    "1,1,1,0", "2,2,2,0", "5,3,1,3", "4,6,2,3", "3,5,1,4", "6,4,2,4",
};

bool create_edge_frame_buffer(IntrusivePointer<FrameBuffer>& frame_buffer, std::shared_ptr<Texture> const& texture,
                              std::shared_ptr<RenderBuffer> const& depth_buffer) {
    std::array const elements = {
        FrameBufferElement{.slot = FrameBufferSlot::color0, .type = FrameBufferElementType::texture, .texture = texture},
        FrameBufferElement{.slot = FrameBufferSlot::depth, .type = FrameBufferElementType::render_buffer, .render_buffer = depth_buffer},
    };
    frame_buffer = build_frame_buffer(FrameBufferUsage::smaa, elements.size(), elements.data());
    return frame_buffer != nullptr;
}

bool separate_sampler_registers() {
    return Renderer::instance()->get_boolean(RendererBoolean::separate_sampler_registers);
}
}

IntrusivePointer<HighLevelShaderDescription> SMAAManager::create_shader_description() {
    auto const width = requested_size.width;
    auto const height = requested_size.height;
    auto* const program = new HighLevelShaderDescription();
    IntrusivePointer<HighLevelShaderDescription> result(program);
    program->set_target(HighLevelShaderLanguage::glsl_1_50, "SMAA_GLSL_3", true);
    program->set_target(HighLevelShaderLanguage::glsl_4_00, "SMAA_GLSL_4", true);
    program->set_target(HighLevelShaderLanguage::hlsl_3_0, "SMAA_HLSL_3", true);
    program->set_target(HighLevelShaderLanguage::hlsl_4_0, "SMAA_HLSL_4", true);
    program->set_target(HighLevelShaderLanguage::hlsl_4_1, "SMAA_HLSL_4_1", true);
    std::array<char, DESCRIPTION_BUFFER_SIZE> pixel_size{};
    std::snprintf(pixel_size.data(), pixel_size.size(), "#define SMAA_PIXEL_SIZE float2(1.0 / %d.0, 1.0 / %d.0)\n", width, height);
    std::string common;
    common.append(pixel_size.data());
    common.append("#define SMAA_PRESET_LOW 0\n");
    common.append("#define SMAA_PRESET_MEDIUM 0\n");
    common.append("#define SMAA_PRESET_HIGH 1\n");
    common.append("#define SMAA_PRESET_ULTRA 0\n");
    common.append("#define SMAA_FORCE_DIAGONAL_DETECTION 0\n");
    common.append("#define SMAA_FORCE_CORNER_DETECTION 0\n");
    std::string vertex_source(common);
    std::string pixel_source(common);
    vertex_source.append("#define SMAA_ONLY_COMPILE_VS 1\n");
    vertex_source.append(lookup_textures->shader_source);
    pixel_source.append("#define SMAA_ONLY_COMPILE_PS 1\n");
    pixel_source.append(lookup_textures->shader_source);
    program->move_stage_source(ShaderStage::vertex, &vertex_source);
    program->move_stage_source(ShaderStage::pixel, &pixel_source);
    return result;
}

bool SMAAManager::create_edge_texture() {
    auto const render_size = requested_size;
    auto first_edge_texture_flags = edge_texture_flags;
    edge_textures[0] = create_render_texture(&render_size, PixelFormat::rgba8, &first_edge_texture_flags, 0);
    if (edge_textures[0] == nullptr) {
        return false;
    }
    auto second_edge_texture_flags = edge_texture_flags;
    edge_textures[1] = create_render_texture(&render_size, PixelFormat::rgba8, &second_edge_texture_flags, 0);
    return edge_textures[1] != nullptr;
}

bool SMAAManager::create_render_buffers() {
    auto const render_size = requested_size;
    depth_buffer = create_shared_render_buffer(PixelFormat::depth24_stencil8, false, &render_size, 0, 0);
    if (depth_buffer == nullptr) {
        return false;
    }
    if (!create_edge_frame_buffer(edge_frame_buffers[0], edge_textures[0], depth_buffer)) {
        return false;
    }
    return create_edge_frame_buffer(edge_frame_buffers[1], edge_textures[1], depth_buffer);
}

bool SMAAManager::create_edge_detection_program() {
    JobState job;
    auto program = create_shader_description();
    auto& description = *program.get();
    description.declare_texture("colorTexGamma");
    description.declare_attribute("position_in", POSITION_COMPONENTS);
    description.declare_attribute("texcoord_in", TEXTURE_COORDINATE_COMPONENTS);
    description.declare_varying("svPosition", POSITION_COMPONENTS, NO_SLOT);
    description.declare_varying("texcoord", TEXTURE_COORDINATE_COMPONENTS, NO_SLOT);
    description.declare_varying("offset", POSITION_COMPONENTS, EDGE_OFFSET_COUNT);
    description.define_hlsl_vector_types(ShaderStage::vertex);
    std::string vertex_code;
    vertex_code.append("  float2 tc;\n");
    vertex_code.append("  float4 toffs[3];\n");
    vertex_code.append("  tc = texcoord_in;\n");
    vertex_code.append("  SMAAEdgeDetectionVS(position_in, svPosition, tc, toffs);\n");
    vertex_code.append("  offset[0] = toffs[0];\n");
    vertex_code.append("  offset[1] = toffs[1];\n");
    vertex_code.append("  offset[2] = toffs[2];\n");
    vertex_code.append("  texcoord = tc;\n");
    description.set_vertex_code(&vertex_code);
    std::string pixel_code("  col = SMAALumaEdgeDetectionPS(texcoord, offset, colorTexGamma);\n");
    description.set_pixel_code(&pixel_code, "col", false);
    ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n"
    "{\n"
    "  float3 array0 = pos;\n"
    "  float2 array1 = texcoord0;\n"
    "  startPass(\"postFXWithDSPass\", attrib0 = array0, attrib1 = array1)\n"
    "  {\n"
    "    depthFunc(always);\n"
    "    noDepthWrite();\n"
    "    stencilTest\n"
    "    {\n"
    "      stencilOp(replace, replace, replace);\n"
    "      stencilFunc(always, 1, 255);\n"
    "    }\n"
    "    bindHighLevelShaders();\n");
    source.text.append(separate_sampler_registers() ? "    setSampler(\"LinearSampler\", linear, clamp);\n"
    "    startTex();\n"
    "      useTexReg(\"colorTexGamma\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user0);\n" : "    startTex();\n"
    "      useTexReg(\"colorTexGamma\");\n"
    "      useTexSampler(linear, clamp);\n"
    "      bindMapTex(user0);\n");
    source.text.append("  }\n}\n");
    programs[EDGE_DETECTION_PROGRAM_INDEX] = program->compile_shader(job, source);
    return programs[EDGE_DETECTION_PROGRAM_INDEX] != nullptr;
}

bool SMAAManager::create_blending_weight_program() {
    JobState job;
    for (std::size_t index = 0; index < BLENDING_WEIGHT_PROGRAM_COUNT; ++index) {
        auto program = create_shader_description();
        auto& description = *program.get();
        description.declare_texture("edgesTex");
        description.declare_texture("areaTex");
        description.declare_texture("searchTex");
        description.declare_attribute("position_in", POSITION_COMPONENTS);
        description.declare_attribute("texcoord_in", TEXTURE_COORDINATE_COMPONENTS);
        description.declare_varying("svPosition", POSITION_COMPONENTS, NO_SLOT);
        description.declare_varying("texcoord", TEXTURE_COORDINATE_COMPONENTS, NO_SLOT);
        description.declare_varying("pixcoord", TEXTURE_COORDINATE_COMPONENTS, NO_SLOT);
        description.declare_varying("offset", POSITION_COMPONENTS, EDGE_OFFSET_COUNT);
        description.define_hlsl_vector_types(ShaderStage::vertex);
        std::string vertex_code;
        vertex_code.append("  float2 tc;\n");
        vertex_code.append("  float4 toffs[3];\n");
        vertex_code.append("  tc = texcoord_in;\n");
        vertex_code.append("  SMAABlendingWeightCalculationVS(position_in, svPosition, tc, pixcoord, toffs);\n");
        vertex_code.append("  offset[0] = toffs[0];\n");
        vertex_code.append("  offset[1] = toffs[1];\n");
        vertex_code.append("  offset[2] = toffs[2];\n");
        vertex_code.append("  texcoord = tc;\n");
        description.set_vertex_code(&vertex_code);
        std::string pixel_code("  int4 subsampleIndices = int4(");
        pixel_code.append(index == 0 ? "0,0,0,0" : SUBSAMPLE_INDICES[index - 1]);
        pixel_code.append(");\n");
        pixel_code.append("  col = SMAABlendingWeightCalculationPS(texcoord, pixcoord, offset, edgesTex, areaTex, searchTex, subsampleIndices);\n");
        description.set_pixel_code(&pixel_code, "col", false);
        ShaderSource source;
        source.text.append("nl3drenderprogram.1.0\n"
    "{\n"
    "  float3 array0 = pos;\n"
    "  float2 array1 = texcoord0;\n"
    "  startPass(\"postFXWithDSPass\", attrib0 = array0, attrib1 = array1)\n"
    "  {\n"
    "    depthFunc(always);\n"
    "    noDepthWrite();\n"
    "    stencilTest\n"
    "    {\n"
    "      stencilOp(keep, keep, keep);\n"
    "      stencilFunc(equal, 1, 255);\n"
    "    }\n"
    "    bindHighLevelShaders();\n");
        source.text.append(separate_sampler_registers() ? "    setSampler(\"PointSampler\", point, clamp);\n"
    "    setSampler(\"LinearSampler\", linear, clamp);\n"
    "    startTex();\n"
    "      useTexReg(\"edgesTex\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user0);\n"
    "    nextTex();\n"
    "      useTexReg(\"areaTex\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user1);\n"
    "    nextTex();\n"
    "      useTexReg(\"searchTex\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user2);\n" : "    startTex();\n"
    "      useTexReg(\"edgesTex\");\n"
    "      useTexSampler(linear, clamp);\n"
    "      bindMapTex(user0);\n"
    "    nextTex();\n"
    "      useTexReg(\"areaTex\");\n"
    "      useTexSampler(linear, clamp);\n"
    "      bindMapTex(user1);\n"
    "    nextTex();\n"
    "      useTexReg(\"searchTex\");\n"
    "      useTexSampler(point, clamp);\n"
    "      bindMapTex(user2);\n");
        source.text.append("  }\n}\n");
        programs[BLENDING_WEIGHT_PROGRAM_FIRST_INDEX + index] = program->compile_shader(job, source);
    }
    for (std::size_t index = 0; index < BLENDING_WEIGHT_PROGRAM_COUNT; ++index) {
        if (programs[BLENDING_WEIGHT_PROGRAM_FIRST_INDEX + index] == nullptr) {
            return false;
        }
    }
    return true;
}

bool SMAAManager::create_neighborhood_blending_program(bool emission_only) {
    JobState job;
    auto program = create_shader_description();
    auto& description = *program.get();
    description.declare_texture("colorTex");
    description.declare_texture("blendTex");
    description.declare_attribute("position_in", POSITION_COMPONENTS);
    description.declare_attribute("texcoord_in", TEXTURE_COORDINATE_COMPONENTS);
    description.declare_varying("svPosition", POSITION_COMPONENTS, NO_SLOT);
    description.declare_varying("texcoord", TEXTURE_COORDINATE_COMPONENTS, NO_SLOT);
    description.declare_varying("offset", POSITION_COMPONENTS, NEIGHBORHOOD_OFFSET_COUNT);
    description.define_hlsl_vector_types(ShaderStage::vertex);
    std::string vertex_code;
    vertex_code.append("  float2 tc;\n");
    vertex_code.append("  float4 toffs[2];\n");
    vertex_code.append("  tc = texcoord_in;\n");
    vertex_code.append("  SMAANeighborhoodBlendingVS(position_in, svPosition, tc, toffs);\n");
    vertex_code.append("  texcoord = tc;\n");
    vertex_code.append("  offset[0] = toffs[0];\n");
    vertex_code.append("  offset[1] = toffs[1];\n");
    description.set_vertex_code(&vertex_code);
    std::string pixel_code("  col = SMAANeighborhoodBlendingPS(texcoord, offset, colorTex, blendTex);\n");
    description.set_pixel_code(&pixel_code, "col", false);
    ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n"
    "{\n"
    "  float3 array0 = pos;\n"
    "  float2 array1 = texcoord0;\n");
    source.text.append(emission_only ? "  startPass(\"emissionTexOnlyPass\", attrib0 = array0, attrib1 = array1)\n" : "  startPass(\"postFXPass\", attrib0 = array0, attrib1 = array1)\n");
    source.text.append("  {\n"
    "    depthFunc(always);\n"
    "    noDepthWrite();\n"
    "    bindHighLevelShaders();\n");
    source.text.append(separate_sampler_registers() ? "    setSampler(\"LinearSampler\", linear, clamp);\n"
    "    startTex();\n"
    "      useTexReg(\"colorTex\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user0);\n"
    "    nextTex();\n"
    "      useTexReg(\"blendTex\");\n"
    "      noSamplerFromTex();\n"
    "      bindMapTex(user1);\n" : "    startTex();\n"
    "      useTexReg(\"colorTex\");\n"
    "      useTexSampler(linear, clamp);\n"
    "      bindMapTex(user0);\n"
    "    nextTex();\n"
    "      useTexReg(\"blendTex\");\n"
    "      useTexSampler(linear, clamp);\n"
    "      bindMapTex(user1);\n");
    source.text.append("  }\n}\n");
    auto const index = emission_only ? NEIGHBORHOOD_BLENDING_EMISSION_PROGRAM_INDEX : NEIGHBORHOOD_BLENDING_PROGRAM_INDEX;
    programs[index] = program->compile_shader(job, source);
    return programs[index] != nullptr;
}

bool SMAAManager::create_post_effect_shader(std::shared_ptr<Shader>& target, JobState& job, char const* path_text, char const* define) {
    auto const material = Material::create();
    ShaderDefineSet defines;
    if (define != nullptr) {
        defines.vertex.define(define);
    }
    FilePath const path(path_text);
    auto source = load_shader_source(job, path, &defines);
    material->set_shader_source_moved(source);
    FilePath const directory{};
    auto flags = ShaderFlag::screen_space;
    target = create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
    return target != nullptr;
}

bool SMAAManager::create_forward_buffer_program() {
    JobState job;
    return create_post_effect_shader(forward_buffer_program, job, "base:data/shaders/taa/resolve.nlrp", "RENDER_TO_FORWARD_BUFFER");
}

bool SMAAManager::create_copy_emission_program() {
    JobState job;
    return create_post_effect_shader(programs[COPY_EMISSION_PROGRAM_INDEX], job, "base:data/shaders/taa/copy_emission_to_gamma_smaa.nlrp", nullptr);
}
}
