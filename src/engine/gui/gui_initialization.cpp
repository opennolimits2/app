#include "engine/gui/gui_initialization.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/gui/custom_texture_set.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_general_callback.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/texture_glyph.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/matrix_state.hpp"
#include "engine/partial_texture.hpp"
#include "engine/projection.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader_program.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace engine {

MatrixStateBit& projection_state_bits() {
    return SceneMatrixState::instance().matrices.valid_bits;
}

}

namespace engine::gui {

namespace {

constexpr auto video_program_options = ShaderProgramOption::no_fog | ShaderProgramOption::non_solid | ShaderProgramOption::no_shadow_receive |
                                       ShaderProgramOption::no_shadow_cast | ShaderProgramOption::no_pixel_clip;
constexpr auto gui_program_options = video_program_options | ShaderProgramOption::linear_shading | ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto linear_gui_shader_flags = ShaderFlag::screen_space | ShaderFlag::float_color;
constexpr std::int32_t GUI_TEXTURE = 0x2f;
constexpr std::int32_t VIDEO_PLANE_COUNT = 3;

}

GuiParameters& gui_parameters() {
    static GuiParameters parameters;
    return parameters;
}

MouseState& mouse_state() {
    static MouseState state;
    return state;
}

void set_mouse_state(MouseState const* state) {
    mouse_state() = *state;
}

bool mouse_tracking() {
    return mouse_state().tracking;
}

Vector3<float> const& tracked_pointer_origin() {
    return mouse_state().position;
}

Vector3<float> const& tracked_pointer_direction() {
    return mouse_state().direction;
}

Vector2<float>& tracked_stick_input() {
    return mouse_state().stick;
}

MouseButtonMasks& mouse_button_masks() {
    static MouseButtonMasks masks;
    return masks;
}

std::array<ButtonRepeat, 8>& button_repeats() {
    static std::array<ButtonRepeat, 8> repeats;
    return repeats;
}

std::vector<std::uint8_t>& held_keys() {
    static std::vector<std::uint8_t> keys;
    return keys;
}

std::uint32_t& tracked_view_generation() {
    static std::uint32_t generation = 0;
    return generation;
}

SystemCursorType& mouse_cursor_shape() {
    static auto shape = SystemCursorType::arrow;
    return shape;
}

GuiParameters* current_parameters() {
    return &gui_parameters();
}

void set_font_smoothing(bool enabled) {
    auto* const state = GuiState::instance();
    auto& parameters = gui_parameters();
    if (state == nullptr || parameters.font_smoothing == enabled) {
        return;
    }
    parameters.font_smoothing = enabled;
    state->load_skin(&parameters);
}

void set_skin_variant(std::string const& variant) {
    if (GuiState::instance() == nullptr) {
        return;
    }
    auto& parameters = gui_parameters();
    if (variant == parameters.skin_variant) {
        return;
    }
    parameters.skin_variant = variant;
    GuiState::instance()->load_skin(&parameters);
}

void set_scale(float factor) {
    auto* const state = GuiState::instance();
    auto& parameters = gui_parameters();
    if (state == nullptr || parameters.scale_factor == factor) {
        return;
    }
    parameters.scale_factor = factor;
    state->load_skin(&parameters);
}

GuiRenderer::GuiRenderer() : data(std::make_unique<GuiRendererData>()) {}

bool create_gui_material(void*, JobState& job, GuiMaterial* material, bool head_mounted_mode, bool linear_blending, bool always_on_top) {
    auto const shader_flags = linear_blending ? linear_gui_shader_flags : ShaderFlag::screen_space;
    auto const prepare = [&](ShaderProgram& program) {
        program.render_path = linear_blending ? RenderPath::forward : RenderPath::post_fx;
        if (!linear_blending || always_on_top) {
            program.set_depth_function_always();
            program.options |= ShaderProgramOption::no_depth_write;
        }
        program.set_color_from_vertex();
        program.set_alpha_from_vertex();
    };
    auto const create = [&](std::shared_ptr<ShaderProgram> const& program, IntrusivePointer<Material> const& created) {
        created->set_shader_program(program);
        FilePath const directory;
        auto flags = shader_flags;
        return create_material_shader(job, created.get(), directory, nullptr, &flags, 0);
    };
    {
        auto const created = Material::create();
        auto program = make_shader_program();
        program->options |= gui_program_options;
        prepare(*program);
        program->set_fade();
        if (head_mounted_mode) {
            program->options |= ShaderProgramOption::alpha_test;
            program->alpha_reference = 0.07f;
        }
        auto* unit = program->tex_unit(0);
        unit->set_engine_texture(GUI_TEXTURE);
        unit->set_tc_gen_base();
        program->shader_core.assign("result = mul(tex0, color);");
        material->blended = create(program, created);
    }
    auto const blended_created = material->blended != nullptr;
    {
        auto const created = Material::create();
        auto program = make_shader_program();
        program->options |= gui_program_options;
        prepare(*program);
        auto* unit = program->tex_unit(0);
        unit->set_engine_texture(GUI_TEXTURE);
        unit->set_tc_gen_base();
        program->shader_core.assign("result.rgb = mul(tex0, color); result.a = 1;");
        material->opaque = create(program, created);
    }
    auto const first_created = blended_created && material->opaque != nullptr;
    {
        auto const created = Material::create();
        auto program = make_shader_program();
        auto const options = program->options;
        program->options = options | video_program_options;
        if (linear_blending) {
            program->render_path = RenderPath::forward;
            program->options = options | gui_program_options;
            if (always_on_top) {
                program->set_depth_function_always();
                program->options |= ShaderProgramOption::no_depth_write;
            }
        } else {
            program->render_path = RenderPath::post_fx;
            program->set_depth_function_always();
            program->options |= ShaderProgramOption::no_depth_write;
        }
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        if (head_mounted_mode) {
            program->set_fade();
        }
        for (std::int32_t index = 0; index < VIDEO_PLANE_COUNT; ++index) {
            auto* unit = program->tex_unit(index);
            unit->set_engine_texture(GUI_TEXTURE + index);
            unit->set_tc_gen_base();
        }
        program->shader_core.assign(
            "tmp0.r = sub(tex0.r, 0.0625);\ntmp0.r = mul(1.1643, tmp0.r);\ntmp0.g = sub(tex1.r, 0.5);\ntmp0.b = sub(tex2.r, 0.5);\ntmp2.r = "
            "mad(1.5958, tmp0.b, tmp0.r);\ntmp1.r = mad(-0.39173, tmp0.g, tmp0.r);\ntmp2.g = mad(-0.8129, tmp0.b, tmp1.r);\ntmp2.b = mad(2.017, "
            "tmp0.g, tmp0.r);\ntmp2.a = 1;\n");
        if (linear_blending) {
            program->shader_core.append("tmp2.rgb = mul(tmp2, tmp2);\n");
        }
        program->shader_core.append("result = mul(tmp2, color);\n");
        program->shader_core.shrink_to_fit();
        material->video = create(program, created);
    }
    return first_created && material->video != nullptr;
}

bool GuiRenderer::initialize(JobState& job, bool head_mounted_mode) {
    if (!create_gui_material(this, job, &data->materials[0], head_mounted_mode, false, false)) {
        return false;
    }
    if (!create_gui_material(this, job, &data->materials[1], head_mounted_mode, true, false)) {
        return false;
    }
    return create_gui_material(this, job, &data->materials[2], head_mounted_mode, true, true);
}

IntrusivePointer<FunctionGuiTimerCallback> make_function_timer_callback(GuiTimerFunction function) {
    return IntrusivePointer<FunctionGuiTimerCallback>{new FunctionGuiTimerCallback(function)};
}

void register_timer(GuiTimerCallback* timer) {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    state->animation_clients.push_back(IntrusivePointer<GuiTimerCallback>::retained(timer));
    timers_changed_storage = true;
}

void tick_timers(std::uint32_t) {
    auto* state = GuiState::instance();
    if (state == nullptr || fatal_shutdown_started() != 0) {
        return;
    }
    if (auto* head_mounted = state->head_mounted.get(); head_mounted != nullptr) {
        if (head_mounted->active == HeadMountedPointerMode::mouse && (head_mounted_gui_input_active || mouse_tracking())) {
            if (static_cast<std::uint32_t>(System::milliseconds()) - head_mounted->activity_milliseconds >= 0xbb9u) {
                head_mounted->active = HeadMountedPointerMode::inactive;
            }
        }
        if (head_mounted->pending_layout_valid && head_mounted->active != HeadMountedPointerMode::inactive) {
            head_mounted->layout = head_mounted->pending_layout;
            if (head_mounted->layout.size.width != state->layout.size.width || head_mounted->layout.size.height != state->layout.size.height ||
                head_mounted->layout.depth != state->layout.depth) {
                state->apply_layout(&head_mounted->layout);
            }
        }
    }
    auto const now = static_cast<std::int32_t>(System::milliseconds());
    auto* current = GuiState::instance();
    GUIEvent const event(static_cast<std::int32_t>(EventType::timer), nullptr, now, 0);
    current->process_event(event);
    notify_repaint_listeners();
}

void notify_repaint_listeners() {
    if (!repaint_request_storage) {
        return;
    }
    auto expected = 0;
    std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1);
    repaint_listeners_stopped = false;
    auto const& listeners = GuiState::instance()->repaint_listeners;
    for (auto const& listener : listeners) {
        static_cast<GuiGeneralCallback*>(listener.get())->invoke();
        if (repaint_listeners_stopped) {
            break;
        }
    }
}

bool initialize(JobState& job, GuiParameters const& parameters) {
    head_mounted_gui_storage = parameters.head_mounted;
    head_mounted_gui_pending_storage = false;
    if (GuiState::instance() != nullptr) {
        GuiState::owned_instance().reset();
        GuiState::instance() = nullptr;
    }
    GuiState::owned_instance() = std::make_unique<GuiState>();
    auto* state = GuiState::owned_instance().get();
    GuiState::instance() = state;
    if (!parameters.settings_path.text.empty()) {
        state->recent_data.load(job, parameters.settings_path);
        state = GuiState::instance();
    }
    state->batch_registry = std::make_unique<GuiBatchRegistry>(parameters.head_mounted);
    GuiState::instance()->batch_registry->initialize();
    auto& stored_parameters = gui_parameters();
    stored_parameters.skin_path.assign(parameters.skin_path);
    stored_parameters.settings_path.assign(parameters.settings_path);
    stored_parameters.skin_variant = parameters.skin_variant;
    stored_parameters.viewport = parameters.viewport;
    stored_parameters.layout = parameters.layout;
    stored_parameters.scale_factor = parameters.scale_factor;
    stored_parameters.font_smoothing = parameters.font_smoothing;
    stored_parameters.head_mounted = parameters.head_mounted;
    auto* head_mounted_state = GuiState::instance();
    if (parameters.head_mounted) {
        head_mounted_state->head_mounted = std::make_unique<HeadMountedGuiState>();
    } else {
        head_mounted_state->head_mounted.reset();
    }
    mutable_application_active = ApplicationActivation::activated;
    mouse_mode_storage = 0;
    character_suppressed_storage = false;
    repaint_request_storage = false;
    mouse_cursor_shape() = SystemCursorType::arrow;
    tracked_view_generation() = 0;
    wait_cursor_depth = 0;
    held_keys().clear();
    auto* skin_state = GuiState::instance();
    skin_state->skin = std::make_unique<Skin>();
    auto const loaded = GuiState::instance()->skin->load(job, parameters, parameters.skin_variant);
    if (!loaded) {
        GuiState::instance()->skin->reset();
    }
    auto* renderer_state = GuiState::instance();
    renderer_state->renderer = std::make_unique<GuiRenderer>();
    if (!GuiState::instance()->renderer->initialize(job, parameters.head_mounted)) {
        return false;
    }
    auto* graphics_state = GuiState::instance();
    graphics_state->graphics = std::make_unique<Graphics>(false);
    start_milliseconds_storage = static_cast<std::uint32_t>(System::milliseconds());
    auto created = Renderer::instance()->create_timer(20, &tick_timers);
    GuiState::instance()->timer.reset(std::exchange(created.timer, nullptr));
    GuiState::instance()->timer->start();
    return loaded;
}

void GuiRenderer::begin(RendererContext* render_context, GuiParameters const* parameters, GuiRenderParameters const* render_parameters,
                        bool overlay) {
    context = render_context;
    auto* render_renderer = render_context->renderer;
    Renderer::current_projection_matrix(&projection);
    Renderer::current_view_matrix(&transform, &view_is_similarity);
    viewport_state = gui_viewport_state();
    overlay_requested = overlay;
    overlay_pass = false;
    head_mounted_view = parameters->head_mounted && !render_parameters->mirrors_head_mounted;
    Matrix4x4<float> projection_matrix;
    Matrix4x3rm<float> view_matrix;
    if (head_mounted_view) {
        cylinder_center = {.x = static_cast<float>(parameters->layout.size.width) * 0.5f, .y = static_cast<float>(parameters->layout.size.height) * 0.5f};
        cylinder_angular_scale = parameters->layout.depth;
        depth = 0.0f;
        auto inverse = render_parameters->view_transform;
        auto const head = render_parameters->view_transform;
        head.invert_affine_into(inverse);
        view_matrix = transform * inverse;
        projection_matrix = projection;
    } else {
        cylinder_center = {};
        cylinder_angular_scale = 0.0f;
        set_orthographic_projection(projection_matrix, 0.0f, static_cast<float>(viewport_state.width), 0.0f, static_cast<float>(viewport_state.height), -1.0f,
                                    1.0f);
        render_renderer->half_texel_view_matrix(&view_matrix);
    }
    Renderer::set_current_matrices(&projection_matrix, &view_matrix, CurrentMatricesFlag::model_view_is_similarity);
}

void GuiRenderer::end() {
    if (dynamic_draw != nullptr) {
        if (draw_mode == DrawMode::material) {
            end_gui_material_pass(gui_material_pass());
        }
        if (dynamic_draw != nullptr) {
            end_dynamic_draw(dynamic_draw);
            dynamic_draw = nullptr;
        }
    }
    release_global_textures(GLOBAL_TEXTURE_SLOT, 1);
    Renderer::set_current_matrices(&projection, &transform, view_is_similarity ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    context = nullptr;
}

void GuiRenderer::set_overlay_pass(bool pass) {
    if (overlay_pass == pass) {
        return;
    }
    if (dynamic_draw != nullptr) {
        if (draw_mode == DrawMode::material) {
            end_gui_material_pass(gui_material_pass());
        }
        if (dynamic_draw != nullptr) {
            end_dynamic_draw(dynamic_draw);
            dynamic_draw = nullptr;
        }
    }
    overlay_pass = pass;
}

namespace {
constexpr Vector2<float> FLAT_THIRD_AND_FOURTH_TEXCOORD{0.0f, 1.0f};

constexpr std::array<float, 8> RECT_TEXTURE_COORDINATES{0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f};

Vector2<float> texture_coordinate_pair(GuiQuad const* quad, std::size_t index) {
    return {.x = quad->texture_coordinates[index * 2], .y = quad->texture_coordinates[index * 2 + 1]};
}

void emit_vertex(DynamicDraw* target, Vector2<float> texcoord, float x, float y, float z) {
    target->first_texcoord = {texcoord.x, texcoord.y, FLAT_THIRD_AND_FOURTH_TEXCOORD.x, FLAT_THIRD_AND_FOURTH_TEXCOORD.y};
    target->vertex(x, y, z);
}
}

Vector2<float> GuiRenderer::blended_coordinates(Vector2<float> first, Vector2<float> second, float first_weight, float second_weight) {
    auto const weighted_first_x = first.x * first_weight;
    auto const weighted_first_y = first.y * first_weight;
    auto const weighted_second_x = second.x * second_weight;
    auto const weighted_second_y = second.y * second_weight;
    return {.x = weighted_first_x + weighted_second_x, .y = weighted_first_y + weighted_second_y};
}

GuiRenderer::~GuiRenderer() {
    if (dynamic_draw != nullptr) {
        if (draw_mode == DrawMode::material) {
            end_gui_material_pass(gui_material_pass());
        }
        if (dynamic_draw != nullptr) {
            end_dynamic_draw(dynamic_draw);
            dynamic_draw = nullptr;
        }
    }
}

void GuiRenderer::emit_quad(DynamicDraw* target, GuiQuad const* quad) {
    auto const first_coordinates = texture_coordinate_pair(quad, 0);
    auto const second_coordinates = texture_coordinate_pair(quad, 1);
    auto const third_coordinates = texture_coordinate_pair(quad, 2);
    auto const fourth_coordinates = texture_coordinate_pair(quad, 3);
    if (!head_mounted_view) {
        auto const viewport_height = static_cast<float>(viewport_state.height);
        auto const flipped_top = viewport_height - quad->top;
        auto const flipped_bottom = viewport_height - quad->bottom;
        emit_vertex(target, first_coordinates, quad->left, flipped_top, quad->depth);
        emit_vertex(target, second_coordinates, quad->left, flipped_bottom, quad->depth);
        emit_vertex(target, third_coordinates, quad->right, flipped_bottom, quad->depth);
        emit_vertex(target, fourth_coordinates, quad->right, flipped_top, quad->depth);
        return;
    }
    auto const depth_magnitude = std::fabs(quad->depth);
    auto const negative_depth = -depth_magnitude;
    auto const left_angle = (quad->left - cylinder_center.x) * cylinder_angular_scale;
    auto const right_angle = cylinder_angular_scale * (quad->right - cylinder_center.x);
    auto const top_height = (cylinder_angular_scale * (quad->top - cylinder_center.y)) * negative_depth;
    auto const bottom_height = (cylinder_angular_scale * (quad->bottom - cylinder_center.y)) * negative_depth;
    auto const span = std::fabs(left_angle - right_angle);
    auto const requested_segments = static_cast<std::int32_t>(std::ceil(span * 10.0f));
    auto const segment_count = requested_segments > 1 ? requested_segments : 1;
    auto const segment_count_float = static_cast<float>(segment_count);
    auto first_end_angle = right_angle;
    auto first_end_bottom = third_coordinates;
    auto first_end_top = fourth_coordinates;
    if (requested_segments >= 2) {
        auto const step = 1.0f / segment_count_float;
        auto const remaining = 1.0f - step;
        first_end_top = blended_coordinates(first_coordinates, fourth_coordinates, remaining, step);
        first_end_bottom = blended_coordinates(second_coordinates, third_coordinates, remaining, step);
        first_end_angle = left_angle * remaining + right_angle * step;
    }
    auto const left_sine = std::sin(left_angle);
    auto const left_cosine = std::cos(left_angle);
    auto const first_left_x = depth_magnitude * left_sine;
    auto const first_end_sine = std::sin(first_end_angle);
    auto const first_end_cosine = std::cos(first_end_angle);
    auto const first_right_x = depth_magnitude * first_end_sine;
    auto const first_left_z = left_cosine * negative_depth;
    auto const first_right_z = first_end_cosine * negative_depth;
    emit_vertex(target, first_coordinates, first_left_x, top_height, first_left_z);
    emit_vertex(target, second_coordinates, first_left_x, bottom_height, first_left_z);
    emit_vertex(target, first_end_bottom, first_right_x, bottom_height, first_right_z);
    emit_vertex(target, first_end_top, first_right_x, top_height, first_right_z);
    if (requested_segments < 2) {
        return;
    }
    for (std::int32_t segment = 2; segment != segment_count + 1; ++segment) {
        auto const start_fraction = static_cast<float>(segment - 1) / segment_count_float;
        auto const start_remaining = 1.0f - start_fraction;
        auto const start_top = blended_coordinates(first_coordinates, fourth_coordinates, start_remaining, start_fraction);
        auto const start_bottom = blended_coordinates(second_coordinates, third_coordinates, start_remaining, start_fraction);
        auto const start_angle = left_angle * start_remaining + right_angle * start_fraction;
        auto const last_segment = segment == segment_count;
        auto const end_fraction = static_cast<float>(segment) / segment_count_float;
        auto const end_remaining = 1.0f - end_fraction;
        auto const blended_end_top = blended_coordinates(first_coordinates, fourth_coordinates, end_remaining, end_fraction);
        auto const blended_end_bottom = blended_coordinates(second_coordinates, third_coordinates, end_remaining, end_fraction);
        auto const blended_end_angle = left_angle * end_remaining + right_angle * end_fraction;
        auto const end_angle = last_segment ? right_angle : blended_end_angle;
        auto const end_top = last_segment ? fourth_coordinates : blended_end_top;
        auto const end_bottom = last_segment ? third_coordinates : blended_end_bottom;
        auto const start_sine = std::sin(start_angle);
        auto const start_cosine = std::cos(start_angle);
        auto const start_x = depth_magnitude * start_sine;
        auto const end_sine = std::sin(end_angle);
        auto const end_cosine = std::cos(end_angle);
        auto const end_x = depth_magnitude * end_sine;
        auto const start_z = start_cosine * negative_depth;
        auto const end_z = end_cosine * negative_depth;
        emit_vertex(target, start_top, start_x, top_height, start_z);
        emit_vertex(target, start_bottom, start_x, bottom_height, start_z);
        emit_vertex(target, end_bottom, end_x, bottom_height, end_z);
        emit_vertex(target, end_top, end_x, top_height, end_z);
    }
}

void GuiRenderer::begin_text_quads(void* font) {
    set_draw_mode(DrawMode::material, 0xff, font);
    dynamic_draw->begin_primitives(DynamicPrimitiveType::quads);
}

void GuiRenderer::end_text_quads() {
    if (dynamic_draw != nullptr) {
        dynamic_draw->end_primitives();
    }
}

void GuiRenderer::set_text_style(std::uint32_t color, float new_depth) {
    if (dynamic_draw == nullptr) {
        return;
    }
    static_cast<GuiMaterialPass*>(gui_material_pass())->set_color(dynamic_draw, color);
    depth = new_depth;
}

void GuiRenderer::draw_glyph(TextureGlyph const* glyph, Vector2<float>* pen, float glyph_scale) {
    auto* const target = dynamic_draw;
    if (target == nullptr) {
        return;
    }
    auto const position = glyph->advance_pen(glyph_scale, glyph_scale, pen);
    auto const start = glyph->texcoord_start;
    auto const end = glyph->texcoord_end;
    auto const left = position.x * scale.x;
    auto const top = position.y * scale.y;
    auto const scaled_width = glyph->width * glyph_scale;
    auto const right = scaled_width * scale.x + left;
    auto const scaled_height = glyph->height * glyph_scale;
    auto const bottom = scaled_height * scale.y + top;
    GuiQuad const quad = {.depth = depth,
                          .left = left,
                          .top = top,
                          .right = right,
                          .bottom = bottom,
                          .texture_coordinates = {start.x, start.y, start.x, end.y, end.x, end.y, end.x, start.y}};
    emit_quad(target, &quad);
}

void GuiRenderer::begin_textured_quads(std::shared_ptr<Texture> const& texture) {
    set_draw_mode(DrawMode::blended, 0xff, nullptr);
    set_global_texture(GLOBAL_TEXTURE_SLOT, texture);
    dynamic_draw->begin_primitives(DynamicPrimitiveType::quads);
}

void GuiRenderer::end_textured_quads() {
    if (dynamic_draw != nullptr) {
        dynamic_draw->end_primitives();
    }
}

void GuiRenderer::blit_frame_buffer(FrameBuffer* source, std::int32_t x, std::int32_t y, Size const* size, Point const* destination) {
    if (dynamic_draw != nullptr) {
        if (draw_mode == DrawMode::material) {
            end_gui_material_pass(gui_material_pass());
        }
        if (dynamic_draw != nullptr) {
            end_dynamic_draw(dynamic_draw);
            dynamic_draw = nullptr;
        }
    }
    auto* const render_context = context;
    ASSERT(render_context != nullptr);
    auto* const target = render_context->get_render_target();
    std::array<std::int32_t, 2> const source_position = {x, y};
    std::array<std::int32_t, 2> const source_size = {size->width, size->height};
    std::array<std::int32_t, 2> const destination_position = {destination->x, destination->y};
    render_context->blit(source, target, &source_position, &source_size, &destination_position);
}

void GuiRenderer::draw_rect_quad(Vector2<float> const* position, Vector2<float> const* size) {
    auto* const target = dynamic_draw;
    if (target == nullptr) {
        return;
    }
    auto const left = position->x * scale.x;
    auto const top = position->y * scale.y;
    GuiQuad const quad = {.depth = depth,
                          .left = left,
                          .top = top,
                          .right = scale.x * size->x + left,
                          .bottom = scale.y * size->y + top,
                          .texture_coordinates = RECT_TEXTURE_COORDINATES};
    emit_quad(target, &quad);
}

namespace {
constexpr std::int32_t MAXIMUM_PLANE_TEXTURES = 16;
}

void GuiRenderer::draw_custom_texture_set(CustomTextureSet* set, Vector3<float> const* position, std::uint8_t alpha, float width, float height) {
    if (set == nullptr || width <= 0.0f || height <= 0.0f || alpha == 0) {
        return;
    }
    ASSERT(context != nullptr);
    auto const plane_count = set->plane_count();
    if (plane_count < 1) {
        return;
    }
    auto const aspect = width / height;
    for (std::int32_t plane = 0; plane != plane_count; ++plane) {
        CustomTextureInfo info;
        if (!set->plane_info(context, plane, &info)) {
            continue;
        }
        auto const texture_count = std::min(info.texture_count, MAXIMUM_PLANE_TEXTURES);
        if (info.texture_count >= 1) {
            set_draw_mode(info.draw_mode, alpha, nullptr);
            Texture const* first_texture = nullptr;
            for (std::int32_t index = 0; index != texture_count; ++index) {
                auto const plane_texture = set->plane_texture(plane, index);
                set_global_texture(index + GLOBAL_TEXTURE_SLOT, plane_texture);
                if (index == 0) {
                    first_texture = plane_texture.get();
                }
            }
            auto content_aspect = 1.0f;
            if (first_texture != nullptr) {
                content_aspect = info.aspect_ratio * (static_cast<float>(first_texture->size.width) / static_cast<float>(first_texture->size.height));
            }
            auto const scaled_width = scale.x * width;
            auto const scaled_height = scale.y * height;
            auto const left = scale.x * position->x;
            auto const top = scale.y * position->y;
            auto quad_left = left;
            auto quad_top = top;
            auto quad_right = 0.0f;
            auto quad_bottom = 0.0f;
            auto u_start = 0.0f;
            auto u_end = 1.0f;
            auto v_start = 1.0f;
            auto v_end = 0.0f;
            auto has_overlay = false;
            GuiQuad first_overlay;
            GuiQuad second_overlay;
            if (info.layout == CustomTextureLayout::cropped || info.layout == CustomTextureLayout::stretched) {
                quad_right = scaled_width + left;
                quad_bottom = scaled_height + top;
                auto const wider = aspect > content_aspect;
                auto const horizontal_crop = 1.0f - aspect / content_aspect;
                auto const horizontal_start = horizontal_crop * 0.5f + 0.0f;
                auto const horizontal_end = horizontal_crop * -0.5f + 1.0f;
                auto const vertical_crop = 1.0f - content_aspect / aspect;
                auto const vertical_start = vertical_crop * 0.5f + 0.0f;
                auto const vertical_end = vertical_crop * -0.5f + 1.0f;
                if (info.layout == CustomTextureLayout::cropped) {
                    v_start = wider ? vertical_end : 1.0f;
                    v_end = wider ? vertical_start : 0.0f;
                    u_end = wider ? 1.0f : horizontal_end;
                    u_start = wider ? 0.0f : horizontal_start;
                }
            } else if (aspect > content_aspect) {
                auto const crop = 1.0f - content_aspect / aspect;
                auto const margin_start = crop * 0.5f + 0.0f;
                auto const margin_end = crop * -0.5f + 1.0f;
                quad_left = margin_start * scaled_width + left;
                quad_right = margin_end * scaled_width + left;
                quad_bottom = scaled_height + top;
                if (info.layout == CustomTextureLayout::fit_with_overlay) {
                    auto const full_right = scaled_width + left;
                    first_overlay = {.left = left,
                                     .top = top,
                                     .right = quad_left,
                                     .bottom = quad_bottom,
                                     .texture_coordinates = {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f}};
                    second_overlay = {.left = quad_right,
                                      .top = top,
                                      .right = full_right,
                                      .bottom = quad_bottom,
                                      .texture_coordinates = {1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f}};
                    has_overlay = true;
                }
            } else {
                quad_right = scaled_width + left;
                auto const crop = 1.0f - aspect / content_aspect;
                auto const margin_start = crop * 0.5f + 0.0f;
                auto const margin_end = crop * -0.5f + 1.0f;
                quad_top = margin_start * scaled_height + top;
                quad_bottom = margin_end * scaled_height + top;
                if (info.layout == CustomTextureLayout::fit_with_overlay) {
                    auto const full_bottom = scaled_height + top;
                    first_overlay = {.left = left,
                                     .top = top,
                                     .right = quad_right,
                                     .bottom = quad_top,
                                     .texture_coordinates = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f}};
                    second_overlay = {.left = left,
                                      .top = quad_bottom,
                                      .right = quad_right,
                                      .bottom = full_bottom,
                                      .texture_coordinates = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}};
                    has_overlay = true;
                }
            }
            GuiQuad const quad = {.depth = position->z,
                                  .left = quad_left,
                                  .top = quad_top,
                                  .right = quad_right,
                                  .bottom = quad_bottom,
                                  .texture_coordinates = {u_start, v_start, u_start, v_end, u_end, v_end, u_end, v_start}};
            if (auto* const target = dynamic_draw; target != nullptr) {
                target->begin_primitives(DynamicPrimitiveType::quads);
                emit_quad(target, &quad);
                target->end_primitives();
            }
            if (has_overlay) {
                auto const overlay = set->overlay_texture(plane);
                if (overlay != nullptr) {
                    set_draw_mode(DrawMode::blended, alpha, nullptr);
                    set_global_texture(GLOBAL_TEXTURE_SLOT, overlay);
                    if (auto* const target = dynamic_draw; target != nullptr) {
                        target->begin_primitives(DynamicPrimitiveType::quads);
                        first_overlay.depth = position->z;
                        emit_quad(target, &first_overlay);
                        second_overlay.depth = position->z;
                        emit_quad(target, &second_overlay);
                        target->end_primitives();
                    }
                }
            }
        }
        set->finish_plane(plane);
        if (dynamic_draw != nullptr) {
            if (draw_mode == DrawMode::material) {
                end_gui_material_pass(gui_material_pass());
            }
            if (dynamic_draw != nullptr) {
                end_dynamic_draw(dynamic_draw);
                dynamic_draw = nullptr;
            }
        }
        release_global_textures(GLOBAL_TEXTURE_SLOT, static_cast<std::size_t>(static_cast<std::int64_t>(texture_count)));
    }
}
}
