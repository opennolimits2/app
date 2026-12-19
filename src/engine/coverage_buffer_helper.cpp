#include "engine/coverage_buffer_helper.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/coverage_program_slot.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/shader_program_flags.hpp"
#include "engine/shader_source.hpp"
#include "engine/texture.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace engine {
namespace {
constexpr std::int32_t GRID_CELL_SIZE = 8;

constexpr std::int32_t REDUCTION_FACTOR = 6;

constexpr std::int32_t GRID_ROUNDING = GRID_CELL_SIZE - 1;

constexpr std::int32_t REDUCTION_ROUNDING = REDUCTION_FACTOR - 1;

constexpr std::uint32_t COVERAGE_CELL_ALIGNMENT = 0x10;

constexpr std::size_t COVERAGE_CELL_SIZE = 4;

constexpr std::int32_t COVERAGE_DEPTH_TEXTURE_SLOT = 0x2f;

constexpr auto coverage_draw_flags = DynamicVertexFlag::position | DynamicVertexFlag::first_texcoord_two;

constexpr std::int32_t READBACK_CHANNEL_MASK = 0xf;

constexpr std::int32_t COVERAGE_SLOT_COUNT = 3;

constexpr std::size_t COVERAGE_ENVIRONMENT_UNPROJECTION_INDEX = 1;

constexpr std::size_t COVERAGE_ENVIRONMENT_CLIP_PLANE_INDEX = 4;

bool load_occlusion_include(JobState& job, std::string& text) {
    FilePath const path("base:data/shaders/nl3d/occlusion.h");
    return load_text_file(job, path, text, true);
}

bool create_coverage_render_state(CoverageBufferHelper& helper, JobState& job, std::string const& include_text) {
    IntrusivePointer<HighLevelShaderDescription> program(new HighLevelShaderDescription());
    program->set_target(HighLevelShaderLanguage::hlsl_4_1, "HLSL_4_1", false);
    program->set_target(HighLevelShaderLanguage::hlsl_4_1, "NL3D_OCCLUSION_BUFFER_USE_GATHER", false);
    program->set_target(HighLevelShaderLanguage::hlsl_3_0, "HLSL_3_0", false);
    program->set_target(HighLevelShaderLanguage::glsl_4_00, "NL3D_GLSL_4", false);
    program->set_target(HighLevelShaderLanguage::glsl_4_00, "NL3D_OCCLUSION_BUFFER_USE_GATHER", false);
    program->set_target(HighLevelShaderLanguage::glsl_1_50, "NL3D_GLSL_1_5", false);
    program->content->vertex.source.assign("#define COMPILE_VS_ONLY\n");
    program->content->pixel.source.assign("#define COMPILE_PS_ONLY\n#define NL3D_OCCLUSION_BUFFER_TEX_IS_6TH\n");
    program->declare_coverage_interface(include_text);
    ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  float2 array1 = texcoord0;\n  startPass(\"coverageBufferPass\", "
    "attrib0=array0, attrib1=array1)\n  {\n    depthFunc(always);\n    noDepthWrite();\n    bindHighLevelShaders();\n    "
    "setHighLevelUniform(\"User0\", \"u_invTexSize\", \"VSStates\");\n    setHighLevelUniform(\"User0\", \"u_invTexSize\", "
    "\"PSStates\");\n    setHighLevelUniform(\"User1..3\", \"u_depthScreenToPosParm\", \"PSStates\");\n    "
    "setHighLevelUniform(\"User4\", \"u_waterClipPlane\", \"PSStates\");\n");
    source.text.append(Renderer::instance()->get_boolean(RendererBoolean::separate_sampler_registers) ? "    setSampler(\"LinearAndClampSampler\", linear, clamp);\n    startTex();\n      useTexReg(\"depthTex\");\n      "
    "bindMapTex(user0);\n      noSamplerFromTex();\n"
                                                                                                         : "    startTex();\n      useTexReg(\"depthTex\");\n      bindMapTex(user0);\n");
    source.text.append("  }\n}\n");
    auto const material = Material::create();
    material->set_high_level_program(program.get());
    material->set_shader_source_moved(source);
    FilePath const directory{};
    auto flags = program->shader_flags(Renderer::instance(), true);
    helper.render_state = create_material_shader(job, material.get(), directory, nullptr, &flags.value, 0);
    if (helper.render_state != nullptr) {
        return true;
    }
    job.add_error("coverage buffer: Cannot create render state");
    return false;
}
}

float const* CoverageBufferHelper::read_coverage(RendererContext* context, Matrix4x3rm<float>* transformation) {
    auto& slot = programs[current_slot];
    auto* const pixel_reader = slot.pixel_reader.get();
    if (pixel_reader == nullptr || pixel_reader->start_read_result == StartReadResult::failure) {
        return nullptr;
    }
    pixel_reader->finish_read(context, false, coverage_cells);
    *transformation = slot.camera;
    return static_cast<float const*>(coverage_cells);
}

CoverageBufferHelper::~CoverageBufferHelper() {
    reset();
}

std::unique_ptr<CoverageBufferHelper> CoverageBufferHelper::create(JobState& job, gui::Size const* size, gui::Size const* render_size) {
    auto result = std::make_unique<CoverageBufferHelper>();
    auto& helper = *result;
    helper.source_size = *size;
    helper.grid_size = {.width = (render_size->width + GRID_ROUNDING) / GRID_CELL_SIZE, .height = (render_size->height + GRID_ROUNDING) / GRID_CELL_SIZE};
    helper.reduced_size = {.width = (size->width + REDUCTION_ROUNDING) / REDUCTION_FACTOR, .height = (size->height + REDUCTION_ROUNDING) / REDUCTION_FACTOR};
    helper.current_slot = 0;
    helper.inverse_source_size = {1.0f / static_cast<float>(size->width), 1.0f / static_cast<float>(size->height)};
    auto const render_buffer =
        Renderer::instance()->create_render_buffer(PixelFormat::r32_float, false, &helper.reduced_size, 0);
    if (render_buffer == nullptr) {
        job.add_error("CoverageBufferHelper: Cannot create render buffer");
        return {};
    }
    {
        FrameBufferElement const element = {.slot = FrameBufferSlot::color0, .type = FrameBufferElementType::render_buffer, .render_buffer = render_buffer};
        helper.frame_buffer = build_frame_buffer(FrameBufferUsage::coverage, 1, &element);
        if (helper.frame_buffer == nullptr) {
            job.add_error("CoverageBufferHelper: Cannot create frame buffer");
            return {};
        }
    }
    auto const cell_count = static_cast<std::int64_t>(helper.reduced_size.height) * helper.reduced_size.width;
    helper.coverage_cells = static_cast<std::int32_t>(cell_count) != 0
                                ? allocate_aligned_elements(COVERAGE_CELL_ALIGNMENT, COVERAGE_CELL_SIZE, static_cast<std::size_t>(cell_count))
                                : nullptr;
    std::string include_text;
    if (!load_occlusion_include(job, include_text)) {
        return {};
    }
    include_text.push_back('\n');
    if (!create_coverage_render_state(helper, job, include_text)) {
        return {};
    }
    return result;
}

void CoverageBufferHelper::render(RendererContext* context, std::shared_ptr<Texture> const* depth_texture, ViewState* view_state,
                                  Vector4<float> const* parameters) {
    auto* const renderer = context->renderer;
    auto const slot_index = static_cast<std::int64_t>(current_slot);
    auto const source_viewport = view_state->viewport;
    auto* const texture = depth_texture->get();
    ViewportRectangle const target_rectangle = {.x = 0, .y = 0, .width = reduced_size.width, .height = reduced_size.height};
    RenderTargetClear const clear_buffers{};
    context->set_render_target(frame_buffer.get(), &target_rectangle, &clear_buffers);
    ASSERT(texture->size.width == source_size.width && texture->size.height == source_size.height);
    auto const draw_flags = coverage_draw_flags;
    auto* const draw = begin_dynamic_draw(context, render_state.get(), &draw_flags);
    set_global_texture(COVERAGE_DEPTH_TEXTURE_SLOT, *depth_texture);
    auto& environment = mutable_program_environment_parameters();
    environment[0] = {.x = inverse_source_size[0], .y = inverse_source_size[1], .z = 0, .w = 0};
    ViewState copy(*view_state);
    copy.viewport = {.x = 0, .y = 0, .width = reduced_size.width, .height = reduced_size.height};
    Vector2<float> const sample_offset = copy.sample_offset;
    compute_viewport_unprojection(RendererStaticFlags::instance().texture_origin_upper_left, &copy.viewport, &reduced_size,
                                  has_flag(copy.flags, ViewStateFlag::orthographic) ? &copy.projection : nullptr, &copy.tangents, &sample_offset.x,
                                  std::span(environment).subspan<COVERAGE_ENVIRONMENT_UNPROJECTION_INDEX, 3>());
    environment[COVERAGE_ENVIRONMENT_CLIP_PLANE_INDEX] = *parameters;
    gui::Size const texture_size = {.width = texture->size.width, .height = texture->size.height};
    draw->draw_fullscreen_triangle(reduced_size, texture_size, &source_viewport);
    end_dynamic_draw(draw);
    release_global_textures(COVERAGE_DEPTH_TEXTURE_SLOT, 1);
    auto& slot = programs[slot_index];
    if (slot.pixel_reader == nullptr) {
        slot.pixel_reader = renderer->create_pixel_buffer_object();
    }
    slot.pixel_reader->start_read(context, frame_buffer.get(), 0, &target_rectangle, static_cast<PixelFormat>(READBACK_CHANNEL_MASK), false);
    slot.camera = view_state->camera;
    auto const next_slot = current_slot + 1;
    current_slot = next_slot == COVERAGE_SLOT_COUNT ? 0 : next_slot;
}
}
