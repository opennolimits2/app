#include "engine/renderer.hpp"

#include "engine/abstract_input.hpp"
#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/controller_state.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/exposure.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/matrix_state.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_options.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/render_program.hpp"
#include "engine/render_state_shader.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/renderer_shader_conversion.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader_core.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"
#include "engine/shadow.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_attribute_arrays.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
std::array<std::uint64_t, 3> pressed_keys{};

constexpr std::uint32_t LAST_SCAN_CODE = 0x6a;

std::array<std::uint64_t, 2> pressed_scan_codes{};
constexpr std::uint32_t LAST_GLOBAL_TEXTURE_INDEX = 0x3e;
constexpr std::size_t GLOBAL_TEXTURE_LIMIT = 0x3f;
constexpr std::uint64_t TRIANGLE_INDICES = 3;
constexpr std::uint8_t SINGLE_TRIANGLE_INDICES = 3;
constexpr std::size_t RESET_TEXTURE_REFERENCE_COUNT = 0x3f;
constexpr std::size_t LIGHT_TEXTURE_SLOT = 14;
constexpr float FADE_DITHER_SCALE = 0.03125f;
constexpr float DEFAULT_LIGHT_RANGE = 50;
constexpr float DEFAULT_SPOT_CUTOFF = 180;
}

void reset_light(RendererLight& light) {
    Vector4<float> const black = {.x = 0, .y = 0, .z = 0, .w = 1};
    light.position = black;
    light.transformed_position = black;
    light.color = black;
    light.attenuation = {.x = 1, .y = 0, .z = 0, .w = DEFAULT_LIGHT_RANGE};
    light.spot_direction = {.x = 0, .y = 0, .z = -1, .w = -1};
    light.transformed_spot_direction = light.spot_direction;
    light.range_parameters = {.x = 1.0f / 15.0f, .y = 0, .z = 0, .w = DEFAULT_LIGHT_RANGE};
    light.transformation = Matrix4x4<float>::identity();
    light.spot_cutoff = DEFAULT_SPOT_CUTOFF;
    light.state_bits = LightStateBit{};
}

void update_point_light_parameters(RendererLight& state) {
    constexpr float DISABLED_CONE_COSINE = -1.0f;
    auto bits = state.state_bits;
    if (!has_flag(bits, LightStateBit::cutoff) || state.spot_cutoff != DEFAULT_SPOT_CUTOFF) {
        bits |= LightStateBit::cutoff;
        state.state_bits = bits;
        state.dirty_bits |= LightDirtyBit::cutoff;
        state.spot_cutoff = DEFAULT_SPOT_CUTOFF;
        state.spot_direction.w = DISABLED_CONE_COSINE;
        state.transformed_spot_direction.w = DISABLED_CONE_COSINE;
    }
    if (!has_flag(bits, LightStateBit::attenuation_w) || state.attenuation.w != 1.0f) {
        bits |= LightStateBit::attenuation_w;
        state.state_bits = bits;
        state.dirty_bits |= LightDirtyBit::attenuation_w;
        state.attenuation.w = 1.0f;
    }
    if (!has_flag(bits, LightStateBit::parameter_w) || state.range_parameters.w != 1.0f) {
        bits |= LightStateBit::parameter_w;
        state.state_bits = bits;
        state.dirty_bits |= LightDirtyBit::parameter_w;
        state.range_parameters.w = 1.0f;
    }
    if (!has_flag(bits, LightStateBit::cone) || state.transformed_spot_direction.x != 0 || state.transformed_spot_direction.y != 0 ||
        state.transformed_spot_direction.z != 0) {
        state.state_bits = bits | LightStateBit::cone;
        state.dirty_bits |= LightDirtyBit::cone;
        state.spot_direction.x = 0;
        state.spot_direction.y = 0;
        state.spot_direction.z = 0;
        state.transformed_spot_direction.x = 0;
        state.transformed_spot_direction.y = 0;
        state.transformed_spot_direction.z = 0;
    }
}

namespace {
std::uint16_t* write_triangle(std::uint16_t* destination, std::uint16_t const* triangle) {
    destination[0] = triangle[0];
    destination[1] = triangle[1];
    destination[2] = triangle[2];
    return destination + TRIANGLE_INDICES;
}

void seek_forward(TransparentIndexCursor& cursor, bool& pending_flag, std::uint64_t first) {
    auto* const before_first = cursor.sentinel;
    auto* current = cursor.current_item;
    if (current == before_first) {
        return;
    }
    auto pending = pending_flag;
    auto position = cursor.consumed_index_count;
    while (true) {
        if (pending) {
            pending = false;
            position += TRIANGLE_INDICES;
            --current;
            cursor.current_item = current;
            cursor.consumed_index_count = position;
            pending_flag = false;
        } else {
            auto const index_count = current->index_count;
            if (index_count != 0) {
                position += TRIANGLE_INDICES;
                cursor.consumed_index_count = position;
            }
            if (index_count == 0 || index_count == SINGLE_TRIANGLE_INDICES) {
                pending = false;
                --current;
                cursor.current_item = current;
            } else {
                pending = true;
                pending_flag = true;
            }
        }
        if (position >= first || current == before_first) {
            return;
        }
    }
}

void seek_backward(TransparentIndexCursor& cursor, bool& pending_flag, std::uint64_t first) {
    auto* const last = cursor.last_item;
    auto* current = cursor.current_item;
    auto pending = pending_flag;
    auto position = cursor.consumed_index_count;
    while (true) {
        auto* next = current;
        auto toggles = true;
        if (pending) {
            position -= TRIANGLE_INDICES;
            cursor.consumed_index_count = position;
        } else {
            ASSERT(current != last);
            next = current + 1;
            cursor.current_item = next;
            auto const index_count = next->index_count;
            if (index_count != 0) {
                position -= TRIANGLE_INDICES;
                cursor.consumed_index_count = position;
            }
            toggles = index_count == 6;
        }
        if (toggles) {
            pending = !pending;
            pending_flag = pending;
            current = next;
            if (position <= first) {
                return;
            }
            continue;
        }
        pending = 0;
        current = next;
        if (position <= first) {
            return;
        }
    }
}
}

Renderer::Renderer(std::uint32_t const* conventions) {
    auto& singleton = Renderer::instance();
    ASSERT(singleton == nullptr);
    singleton = this;
    auto& flags = RendererStaticFlags::instance();
    flags.frame_logging_supported = false;
    flags.frame_latency_control_available = false;
    auto const bits = *conventions;
    flags.texture_origin_upper_left = (bits & RendererConventions::texture_origin_upper_left) != 0;
    flags.depth_range_zero_to_one = (bits & RendererConventions::depth_range_zero_to_one) != 0;
    flags.half_texel_offset = (bits & RendererConventions::half_texel_offset) != 0;
    flags.front_face_clockwise = false;
    back_buffer_size() = {};
    viewport_cache() = {};
    flags.window_fullscreen_mode = FullscreenMode::windowed;
    flags.frame_latency_mode = FrameLatencyMode::none;
    flags.mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::unknown;
    shadow_sample_offsets_constant = {};
    renderer_state_bits() |= RendererStateBit::shadow_sample_offsets;
    soft_shadow_offsets_constant() = {};
}

bool Renderer::init(RendererFeatures const*, VirtualRealityDevice*) {
    pressed_keys = {};
    pressed_scan_codes = {};
    leveled_log()(LogLevel::detail, "%s", "Compute display modes...\n");
    auto& modes = display_modes();
    modes.clear();
    enumerate_display_modes();
    std::sort(modes.begin(), modes.end(), DisplayModeLess{});
    for (auto const& mode : modes) {
        auto const text = display_mode_text(mode);
        log_at_level(LogLevel::system)("%s\n", text.c_str());
    }
    SceneMatrixState::instance().matrices.valid_bits = {};
    auto& scene = SceneMatrixState::instance();
    scene.matrices.model = Matrix4x4<float>::identity();
    renderer_state_bits() |= RendererStateBit::projection;
    scene.projection = Matrix4x4<float>::identity();
    scene.view_projection_state = Matrix4x4<float>::identity().columns;
    scene.view_state = Matrix4x4<float>::identity().columns;
    MatrixState::current() = &SceneMatrixState::instance().matrices;
    MatrixState::object().valid_bits = {};
    auto& references = RendererLightState::instance().global_textures;
    for (std::size_t index = 0; index < RESET_TEXTURE_REFERENCE_COUNT; ++index) {
        references[index].reset();
    }
    mutable_shadow_matrices_state() = {};
    mutable_shadow_consts_state() = {};
    renderer_state_bits() |= RendererStateBit::shadow_matrices | RendererStateBit::shadow_constants;
    mutable_program_environment_parameters() = {};
    auto& layout = mutable_screen_texture_layout();
    layout.viewport_state_size = {};
    layout.window_size = {};
    layout.window_viewport = {};
    layout.viewport_state_rectangle = {};
    layout.screen_viewport = {};
    engine::screen_texture_parameters_dirty = true;
    reset_post_processing_parameters();
    shadow_gpu_count() = 1;
    shadow_gpu_index = 0;
    auto& flags = RendererStaticFlags::instance();
    flags.cube_capture_renders_color = false;
    auto& light_to_disable = RendererLightState::instance().default_light;
    if (has_flag(light_to_disable.state_bits, LightStateBit::enabled)) {
        light_to_disable.dirty_bits |= LightDirtyBit::enabled;
        light_to_disable.state_bits &= ~LightStateBit::enabled;
        auto const& color = light_to_disable.color;
        if (color.x != 0 || color.y != 0 || color.z != 0 || color.w != 0) {
            light_to_disable.dirty_bits |= LightDirtyBit::color;
            light_to_disable.color = {};
        }
        light_to_disable.texture_slot_index = -1;
        if (light_to_disable.texture != nullptr) {
            if (auto& slot = RendererLightState::instance().global_textures[LIGHT_TEXTURE_SLOT]; slot == light_to_disable.texture) {
                slot.reset();
            }
            light_to_disable.texture.reset();
        }
    }
    auto const* light = &RendererLightState::instance().default_light;
    current_lights() = {light, light, light};
    light_environment_valid() = {};
    Vector4<float> const black = {.x = 0, .y = 0, .z = 0, .w = 1};
    light_environment_vectors() = {black, black, black, black};
    for (auto* lights : {&RendererLightState::instance().point_lights, &RendererLightState::instance().spot_shadow_lights, &RendererLightState::instance().spot_cookie_lights, &RendererLightState::instance().spot_shadow_cookie_lights}) {
        for (auto& each : *lights) {
            reset_light(each);
        }
    }
    packed_fade_value = 1;
    set_packed_fade_parameters(0);
    auto& fade = mutable_fade_uniform();
    fade.z = FADE_DITHER_SCALE;
    fade.w = FADE_DITHER_SCALE;
    render_target_attachment_bits &= ~RenderTargetAttachmentBit::clip_plane;
    mutable_clip_plane_state() = black;
    renderer_state_bits() |= RendererStateBit::clip_plane;
    return true;
}

void generate_transparent_face_indices(std::uint64_t first, std::uint64_t count, std::uint16_t* destination) {
    auto& cursor = transparent_index_cursor();
    auto& pending_flag = cursor.second_triangle_pending;
    if (cursor.consumed_index_count != first) {
        if (cursor.consumed_index_count < first) {
            seek_forward(cursor, pending_flag, first);
        } else {
            seek_backward(cursor, pending_flag, first);
        }
        if (cursor.consumed_index_count != first) {
            return;
        }
    }
    generated_index_first() = first;
    if (count >= TRIANGLE_INDICES) {
        auto* const before_first = cursor.sentinel;
        auto* current = cursor.current_item;
        if (current != before_first) {
            auto pending = pending_flag;
            do {
                if (pending) {
                    pending = false;
                    destination = write_triangle(destination, current->indexed_source.indices.data() + TRIANGLE_INDICES);
                    count -= TRIANGLE_INDICES;
                    first += TRIANGLE_INDICES;
                    --current;
                    cursor.current_item = current;
                    cursor.consumed_index_count = first;
                    pending_flag = false;
                } else {
                    auto const index_count = current->index_count;
                    pending = index_count != 0;
                    if (index_count == 0) {
                        --current;
                        cursor.current_item = current;
                    } else {
                        destination = write_triangle(destination, current->indexed_source.indices.data());
                        count -= TRIANGLE_INDICES;
                        first += TRIANGLE_INDICES;
                        cursor.consumed_index_count = first;
                        if (index_count == SINGLE_TRIANGLE_INDICES) {
                            pending = false;
                            --current;
                            cursor.current_item = current;
                        } else {
                            pending = true;
                            pending_flag = true;
                        }
                    }
                }
            } while (count >= TRIANGLE_INDICES && current != before_first);
        }
    }
    generated_index_end() = first;
}

void report_not_implemented_yet(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    std::string text;
    format_text_arguments(text, format, arguments);
    va_end(arguments);
    log_error("NotImplementedYet: %s\n", text.c_str());
}

void Renderer::set_progress_indicator(float, bool) {
}

void Renderer::set_window_state(gui::Rect const*, WindowState) {
}

void* Renderer::empty_object() {
    return nullptr;
}

bool Renderer::is_software_renderer() {
    return false;
}

void Renderer::set_boolean(RendererBoolean type, bool) {
    report_not_implemented_yet("setBoolean: enum %d", static_cast<std::uint32_t>(type));
}

void Renderer::create_controller_input() {
}

bool Renderer::window_matches_display() const {
    auto const window = get_current_display_mode();
    for (auto const& mode : display_modes()) {
        if (has_flag(mode.flags, DisplayModeFlag::native)) {
            return mode.width == window.width && mode.height == window.height;
        }
    }
    auto const desktop = get_desktop_display_mode();
    return desktop.width == window.width && desktop.height == window.height;
}

void Renderer::invalidate_render_state_cache() {
}

void Renderer::create_shader_pipelines(JobState&) {}

void Renderer::set_frame_logging(std::uint32_t const*) {
}

void Renderer::log_frame_statistics() {}

void Renderer::release_resources() {
    call_pre_destroy_callback();
}

bool Renderer::get_boolean(RendererBoolean type) const {
    switch (type) {
    case RendererBoolean::fullscreen:
    case RendererBoolean::direct3d_9:
    case RendererBoolean::direct3d_11:
    case RendererBoolean::opengl:
    case RendererBoolean::apple_vendor:
    case RendererBoolean::vulkan:
        return false;
    default:
        report_not_implemented_yet("getBoolean: enum %d", static_cast<std::uint32_t>(type));
        return false;
    }
}

void Renderer::get_vector(RendererVector type, float*) const {
    report_not_implemented_yet("getFloatv: enum %d", static_cast<std::uint32_t>(type));
    ASSERT(false);
}

void Renderer::get_integer(RendererInteger type, std::int32_t*) const {
    report_not_implemented_yet("getIntegerv: enum %d", static_cast<std::uint32_t>(type));
    ASSERT(false);
}

void Renderer::get_name(RendererName type, std::string* value) const {
    value->clear();
    report_not_implemented_yet("getString: enum %d", static_cast<std::uint32_t>(type));
}

void set_global_texture(std::int32_t index, std::shared_ptr<Texture const> const& texture) {
    if (static_cast<std::uint32_t>(index) > LAST_GLOBAL_TEXTURE_INDEX) {
        return;
    }
    RendererLightState::instance().global_textures[static_cast<std::size_t>(index)] = std::static_pointer_cast<Texture const>(texture);
}

void release_global_textures(std::int32_t first, std::size_t count) {
    auto const begin = static_cast<std::size_t>(std::int64_t{first});
    auto const end = std::min<std::size_t>(begin + count, GLOBAL_TEXTURE_LIMIT);
    if (end <= begin) {
        return;
    }
    auto& references = RendererLightState::instance().global_textures;
    for (auto index = begin; index < end; ++index) {
        references[index].reset();
    }
}

void register_renderer_object() {
    std::atomic_ref{renderer_object_count()}.fetch_add(1, std::memory_order_acq_rel);
}

void unregister_renderer_object() {
    std::atomic_ref{renderer_object_count()}.fetch_sub(1, std::memory_order_acq_rel);
}

bool is_key_pressed(KeyCode key) {
    if (key > KeyCode::command) {
        return false;
    }
    auto const index = static_cast<std::uint32_t>(key);
    return ((pressed_keys[index >> 6] >> (index & 0x3f)) & 1) != 0;
}

bool is_scan_code_pressed(std::int32_t scan_code) {
    auto const index = static_cast<std::uint32_t>(scan_code);
    if (index > LAST_SCAN_CODE) {
        return false;
    }
    return ((pressed_scan_codes[index >> 6] >> (index & 0x3f)) & 1) != 0;
}

void set_key_pressed(KeyCode key, std::int32_t scan_code, bool pressed) {
    if (key != KeyCode::none && key <= KeyCode::command) {
        auto const index = static_cast<std::uint32_t>(key);
        auto const bit = std::uint64_t{1} << (index & 0x3f);
        auto& word = pressed_keys[index >> 6];
        word = (word & ~bit) | (pressed ? bit : 0);
    }
    auto const scan_index = static_cast<std::uint32_t>(scan_code);
    if (scan_index == 0 || scan_index > LAST_SCAN_CODE) {
        return;
    }
    auto const bit = std::uint64_t{1} << (scan_index & 0x3f);
    auto& word = pressed_scan_codes[scan_index >> 6];
    word = (word & ~bit) | (pressed ? bit : 0);
}
}

namespace engine {
void Renderer::clear_light_view_bits(std::vector<RendererLight>& lights) {
    for (auto& light : lights) {
        light.state_bits &= ~(LightStateBit::position | LightStateBit::cone);
    }
}

void Renderer::current_projection_matrix(Matrix4x4<float>* matrix) {
    *matrix = SceneMatrixState::instance().matrices.model;
}

void Renderer::current_view_matrix(Matrix4x3rm<float>* matrix, bool* model_view_is_similarity) {
    auto request = MatrixStateBit::model_view;
    update_matrix_state(request);
    Matrix4x3rm<float> view;
    convert_to_matrix4x3rm(MatrixState::current()->model_view, view);
    *matrix = view;
    *model_view_is_similarity = MatrixState::current()->model_view_is_similarity;
}

void Renderer::half_texel_view_matrix(Matrix4x3rm<float>* matrix) {
    *matrix = Matrix4x3rm<float>::identity();
    std::array<float, 2> offset;
    get_vector(RendererVector::half_texel_view_offset, offset.data());
    if (offset[0] != 0.0f || offset[1] != 0.0f) {
        matrix->translate_locally(offset[0], offset[1], 0.0f);
    }
}

void Renderer::set_current_matrices(Matrix4x4<float> const* projection, Matrix4x3rm<float> const* view, CurrentMatricesFlag flags) {
    if (projection != nullptr) {
        projection_state_bits() &= ~(MatrixStateBit::view_projection | MatrixStateBit::scene_view_projection);
        auto& scene = SceneMatrixState::instance();
        scene.matrices.model = *projection;
        transpose_matrix4x4(scene.matrices.model, scene.projection);
        renderer_state_bits() |= RendererStateBit::projection;
    }
    SceneMatrixState::instance().matrices.projection_only = has_flag(flags, CurrentMatricesFlag::projection_only);
    if (view == nullptr) {
        return;
    }
    auto& state = SceneMatrixState::instance().matrices;
    state.model_view_is_similarity = has_flag(flags, CurrentMatricesFlag::model_view_is_similarity);
    convert_to_matrix4x4(*view, state.model_view);
    state.valid_bits = MatrixStateBit::model_view;
    state.camera_relative = has_flag(flags, CurrentMatricesFlag::camera_relative);
    light_environment_valid() &= ~LightEnvironmentValidBit::position;
    clear_light_view_bits(RendererLightState::instance().point_lights);
    clear_light_view_bits(RendererLightState::instance().spot_shadow_lights);
    clear_light_view_bits(RendererLightState::instance().spot_cookie_lights);
    clear_light_view_bits(RendererLightState::instance().spot_shadow_cookie_lights);
}

void Renderer::set_screen_layout(std::array<std::int32_t, 2> const* window_size, gui::Rect const* screen_viewport) {
    auto& layout = mutable_screen_texture_layout();
    auto const unchanged = layout.window_size.width == (*window_size)[0] && layout.window_size.height == (*window_size)[1] &&
                           layout.screen_viewport == *screen_viewport;
    if (unchanged) {
        return;
    }
    layout.window_size.width = (*window_size)[0];
    layout.window_size.height = (*window_size)[1];
    layout.screen_viewport = *screen_viewport;
    screen_texture_parameters_dirty = true;
}

ShaderPlatform Renderer::shader_platform(std::int32_t* version) const {
    *version = 0;
    if (get_boolean(RendererBoolean::vulkan)) {
        return ShaderPlatform::vulkan;
    }
    if (get_boolean(RendererBoolean::direct3d_11)) {
        return ShaderPlatform::direct3d_11;
    }
    if (get_boolean(RendererBoolean::direct3d_9)) {
        return ShaderPlatform::direct3d_9;
    }
    if (!get_boolean(RendererBoolean::opengl)) {
        throw_runtime_exception("Unsupported or unknown renderer");
    }
    get_integer(RendererInteger::opengl_version, version);
    return ShaderPlatform::opengl;
}

void Renderer::initialize_device_state(BackBufferSize const* window_size, BackBufferSize const* size) {
    destroy_shadows();
    auto const width = size->width;
    auto const height = size->height;
    window_viewport() = {.x = 0, .y = 0, .width = width, .height = height};
    auto& stored_size = viewport_state_size();
    auto& stored_rectangle = viewport_state_rectangle();
    if (stored_size.width != size->width || stored_size.height != size->height || stored_rectangle.x != 0 || stored_rectangle.y != 0 ||
        stored_rectangle.width != width || stored_rectangle.height != height) {
        stored_size = *size;
        stored_rectangle = {.x = 0, .y = 0, .width = width, .height = height};
        engine::screen_texture_parameters_dirty = true;
    }
    {
        RendererContextLock const lock(this);
        if (get_boolean(RendererBoolean::mrt_srgb_write_detection)) {
            detect_mrt_srgb_write_behaviour(lock.context);
            RendererStaticFlags::instance().mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::same_as_first;
        }
        if (get_boolean(RendererBoolean::multisample_textures) && get_boolean(RendererBoolean::texture_fetch)) {
            detect_msaa_sample_pattern(lock.context);
        }
    }
    call_post_create_callback(window_size, size);
}

namespace {
constexpr std::int32_t TEXTURE_EXTENT = 4;

constexpr auto draw_flags = DynamicVertexFlag::position;

constexpr std::size_t PIXEL_BUFFER_SIZE = 0x40;

constexpr std::int32_t READ_COUNT = 3;

std::shared_ptr<Texture> create_detection_texture(gui::Size const& size, TextureFlag flags) {
    TextureImageLevels levels(size.width, size.height, PixelFormat::rgba8);
    auto result = levels.create_texture(&flags, 0);
    return result;
}

std::shared_ptr<Shader> create_detection_shader(JobState& job) {
    auto const material = Material::create();
    {
        engine::FilePath const path("base:data/shaders/nl3d/detectsrgb.nlrp");
        auto source = load_shader_source(job, path, nullptr);
        material->set_shader_source_moved(source);
    }
    FilePath const directory{};
    auto flags = ShaderFlag::screen_space;
    return create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
}

MrtSrgbWriteBehaviour classify_behaviour(std::int32_t first, std::int32_t second, std::int32_t third) {
    auto const first_to_second = std::abs(first - second);
    auto const first_to_third = std::abs(first - third);
    auto const second_to_third = std::abs(second - third);
    if (first_to_second <= 1 && first_to_third <= 1) {
        log_leveled(LogLevel::detail, "%s", "  sRGB Write behaviour is the same as RT0 for all RTs > 0\n");
        return MrtSrgbWriteBehaviour::same_as_first;
    }
    if (first_to_third <= 1) {
        log_leveled(LogLevel::detail, "%s", "  sRGB Write behaviour can be controlled for each RT independently\n");
        return MrtSrgbWriteBehaviour::independent;
    }
    if (second_to_third <= 1) {
        log_leveled(LogLevel::detail, "%s", "  sRGB Write behaviour is off for all RTs > 0\n");
        return MrtSrgbWriteBehaviour::off_above_first;
    }
    log_leveled(LogLevel::detail, "%s", "sRGB Write behaviour is weird\n");
    return MrtSrgbWriteBehaviour::unknown;
}

bool detect_with_frame_buffer(RendererContext* context, JobState& job, gui::Size const& size, std::shared_ptr<Texture> const& first,
                              std::shared_ptr<Texture> const& second, std::shared_ptr<Texture> const& third,
                              std::shared_ptr<RenderBuffer> const& render_buffer) {
    std::array<FrameBufferElement, 4> const elements = {{
        {.slot = FrameBufferSlot::color0, .type = FrameBufferElementType::texture, .texture = first},
        {.slot = FrameBufferSlot::color1, .type = FrameBufferElementType::texture, .texture = second},
        {.slot = FrameBufferSlot::color2, .type = FrameBufferElementType::texture, .texture = third},
        {.slot = FrameBufferSlot::depth, .type = FrameBufferElementType::render_buffer, .render_buffer = render_buffer},
    }};
    auto const frame_buffer = build_frame_buffer(FrameBufferUsage::srgb_detection, elements.size(), elements.data());
    if (frame_buffer == nullptr) {
        return false;
    }
    auto const shader = create_detection_shader(job);
    if (shader == nullptr) {
        return false;
    }
    auto const previous_target = IntrusivePointer<FrameBuffer>::retained(context->get_render_target());
    auto const saved_viewport = viewport_cache();
    ViewportRectangle const detection_viewport = {.x = 0, .y = 0, .width = TEXTURE_EXTENT, .height = TEXTURE_EXTENT};
    RenderTargetClear const keep_buffers{};
    context->set_render_target(frame_buffer.get(), &detection_viewport, &keep_buffers);
    auto const flags = draw_flags;
    auto* const draw = begin_dynamic_draw(context, shader.get(), &flags);
    draw->draw_fullscreen_depth_triangle(size);
    end_dynamic_draw(draw);
    context->set_render_target(previous_target.get(), &saved_viewport, &keep_buffers);
    log_verbose("Detect sRGB MRT Behaviour\n");
    auto const cache = context->renderer->create_pixel_buffer_object();
    if (cache == nullptr) {
        return false;
    }
    std::unique_ptr<std::uint8_t[]> pixels(new std::uint8_t[PIXEL_BUFFER_SIZE]);
    std::fill_n(pixels.get(), PIXEL_BUFFER_SIZE, std::uint8_t{0xff});
    std::array<bool, READ_COUNT> finished{};
    std::array<std::int32_t, READ_COUNT> values{};
    for (std::int32_t index = 0; index < READ_COUNT; ++index) {
        auto const slot = static_cast<std::size_t>(index);
        if (!cache.get()->start_read(context, frame_buffer.get(), index, &detection_viewport, PixelFormat::rgba8, false)) {
            continue;
        }
        finished[slot] = cache.get()->finish_read(context, true, pixels.get());
        values[slot] = pixels[0];
    }
    log_detail("  Pixels: %d %d %d\n", values[0], values[1], values[2]);
    pixels.reset();
    auto const all_finished = finished[0] && finished[1] && finished[2];
    if (all_finished) {
        RendererStaticFlags::instance().mrt_srgb_write_behaviour = classify_behaviour(values[0], values[1], values[2]);
    }
    return all_finished;
}
}

void Renderer::detect_mrt_srgb_write_behaviour(RendererContext* context) {
    JobState job;
    gui::Size const size = {.width = TEXTURE_EXTENT, .height = TEXTURE_EXTENT};
    std::shared_ptr<Texture> first;
    std::shared_ptr<Texture> second;
    std::shared_ptr<Texture> third;
    std::shared_ptr<RenderBuffer> render_buffer;
    log_leveled(LogLevel::detail, "%s", "Detecting MRT sRGB Write Behaviour...\n");
    first = create_detection_texture(size, TextureFlag::srgb | TextureFlag::render_target);
    second = create_detection_texture(size, TextureFlag::render_target);
    third = create_detection_texture(size, TextureFlag::srgb | TextureFlag::render_target);
    render_buffer = context->renderer->create_render_buffer(PixelFormat::depth16, false, &size, 0);
    auto succeeded = false;
    if (first != nullptr && second != nullptr && third != nullptr) {
        succeeded = detect_with_frame_buffer(context, job, size, first, second, third, render_buffer);
    }
    log_leveled(LogLevel::detail, "%s", succeeded ? "...success\n" : "...failed\n");
}

namespace {
constexpr std::int32_t PROBED_SAMPLE_COUNT = 2;

constexpr std::uint32_t maximum_msaa_mode = 0xff;

constexpr TextureFlag probe_texture_flags = TextureFlag::srgb | TextureFlag::render_target | TextureFlag::point_filter;

constexpr std::int32_t RESOLVE_TEXTURE_SLOT = 0x2f;

constexpr PixelFormat PROBE_FORMAT = PixelFormat::rgba8;

struct QuadCorner {
    float x;
    float y;
};

std::shared_ptr<Texture> create_probe_texture(gui::Size const& size, std::uint8_t msaa) {
    TextureImageLevels levels(size.width, size.height, PROBE_FORMAT);
    auto const flags = probe_texture_flags;
    auto texture = levels.create_texture(&flags, msaa);
    return texture;
}

FrameBufferElement texture_element(FrameBufferSlot slot, std::shared_ptr<Texture> const& texture) {
    return {.slot = slot, .type = FrameBufferElementType::texture, .render_buffer = {}, .texture = texture};
}

std::shared_ptr<Shader> create_probe_shader(JobState& job, char const* path_text) {
    auto const material = Material::create();
    {
        engine::FilePath const path(path_text);
        auto source = load_shader_source(job, path, nullptr);
        material->set_shader_source_moved(source);
    }
    FilePath const directory{};
    auto flags = ShaderFlag::screen_space;
    auto shader = create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
    if (shader == nullptr) {
        log_detail("cannot create rs\n");
    }
    return shader;
}

void draw_quad(DynamicDraw* draw, Vector4<float> const& identifier, std::array<QuadCorner, 4> const& corners) {
    mutable_program_environment_parameters()[0] = identifier;
    draw->begin_primitives(DynamicPrimitiveType::quads);
    for (auto const& corner : corners) {
        draw->vertex(corner.x, corner.y, 0.5f);
    }
    draw->end_primitives();
}

bool read_sample(ReadColorPixelsCache& cache, RendererContext* context, FrameBuffer* frame_buffer, std::int32_t attachment,
                 ViewportRectangle const& rectangle, std::uint8_t* pixels) {
    if (cache.start_read(context, frame_buffer, attachment, &rectangle, PROBE_FORMAT, false) == 0) {
        return false;
    }
    cache.finish_read(context, true, pixels);
    return true;
}
}

void Renderer::detect_msaa_sample_pattern(RendererContext* context) {
    JobState job;
    log_detail("detectMSAASamplePattern...\n");
    auto* const renderer = context->renderer;
    gui::Size const size = {.width = 1, .height = 1};
    std::int32_t mode_count = 0;
    renderer->get_integer(RendererInteger::multisample_mode_count, &mode_count);
    std::int32_t mode = 0;
    auto found = false;
    for (; mode < mode_count; ++mode) {
        std::int32_t samples = mode;
        renderer->get_integer(RendererInteger::multisample_samples, &samples);
        if (samples == PROBED_SAMPLE_COUNT) {
            found = true;
            break;
        }
    }
    if (!found || static_cast<std::uint32_t>(mode) >= maximum_msaa_mode) {
        log_detail("not supported\n");
        return;
    }
    log_leveled(LogLevel::discarded, "Mode: %d\n", mode);
    auto const multisampled_texture = create_probe_texture(size, static_cast<std::uint8_t>(mode));
    if (multisampled_texture == nullptr) {
        log_detail("cannot create render texture\n");
        return;
    }
    std::array<FrameBufferElement, 1> const multisampled_elements = {texture_element(FrameBufferSlot::color0, multisampled_texture)};
    auto const multisampled_frame_buffer = build_frame_buffer(FrameBufferUsage::postfx, multisampled_elements.size(), multisampled_elements.data());
    if (multisampled_frame_buffer == nullptr) {
        log_detail("cannot create frame buffer\n");
        return;
    }
    auto const first_texture = create_probe_texture(size, 0);
    if (first_texture == nullptr) {
        log_detail("cannot create render texture\n");
        return;
    }
    auto const second_texture = create_probe_texture(size, 0);
    if (second_texture == nullptr) {
        log_detail("cannot create render texture\n");
        return;
    }
    std::array<FrameBufferElement, 2> const resolved_elements = {texture_element(FrameBufferSlot::color0, first_texture),
                                                                 texture_element(FrameBufferSlot::color1, second_texture)};
    auto const resolved_frame_buffer = build_frame_buffer(FrameBufferUsage::postfx, resolved_elements.size(), resolved_elements.data());
    if (resolved_frame_buffer == nullptr) {
        log_detail("cannot create frame buffer\n");
        return;
    }
    auto const resolve_shader = create_probe_shader(job, "base:data/shaders/taa/splitup_msaa.nlrp");
    if (resolve_shader == nullptr) {
        return;
    }
    auto const draw_color_shader = create_probe_shader(job, "base:data/shaders/taa/drawcolor.nlrp");
    if (draw_color_shader == nullptr) {
        return;
    }
    auto const previous_target = IntrusivePointer<FrameBuffer>::retained(context->get_render_target());
    auto const saved_viewport = window_viewport();
    ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    RenderTargetClear const keep_buffers{};
    context->set_render_target(multisampled_frame_buffer.get(), &rectangle, &keep_buffers);
    auto const clear_color_buffer = ClearBuffer::color;
    context->clear(&clear_color_buffer, 0, 0);
    auto flags = draw_flags;
    auto* draw = begin_dynamic_draw(context, draw_color_shader.get(), &flags);
    draw_quad(draw, {.x = 1.0f}, {{{-1.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}}});
    draw_quad(draw, {.y = 1.0f}, {{{-1.0f, 0.0f}, {-1.0f, -1.0f}, {0.0f, -1.0f}, {0.0f, 0.0f}}});
    draw_quad(draw, {.z = 1.0f}, {{{0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}}});
    draw_quad(draw, {.w = 1.0f}, {{{0.0f, 0.0f}, {0.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 0.0f}}});
    end_scoped_dynamic_draw(&draw);
    release_global_textures(RESOLVE_TEXTURE_SLOT, 1);
    context->set_render_target(resolved_frame_buffer.get(), &rectangle, &keep_buffers);
    flags = draw_flags;
    draw = begin_dynamic_draw(context, resolve_shader.get(), &flags);
    set_global_texture(RESOLVE_TEXTURE_SLOT, multisampled_texture);
    draw->draw_fullscreen_depth_triangle(size);
    end_scoped_dynamic_draw(&draw);
    release_global_textures(RESOLVE_TEXTURE_SLOT, 1);
    context->set_render_target(previous_target.get(), &saved_viewport, &keep_buffers);
    auto const cache = renderer->create_pixel_buffer_object();
    if (cache != nullptr) {
        auto const byte_count = static_cast<std::size_t>(static_cast<std::int64_t>(size.width) * size.height) * 4;
        auto const pixels = std::make_unique_for_overwrite<std::uint8_t[]>(byte_count);
        std::memset(pixels.get(), 0xff, byte_count);
        if (read_sample(*cache, context, resolved_frame_buffer.get(), 0, rectangle, pixels.get())) {
            log_leveled(LogLevel::discarded, "Sample0: %d %d %d %d\n", pixels[0], pixels[1], pixels[2], pixels[3]);
        }
        if (read_sample(*cache, context, resolved_frame_buffer.get(), 1, rectangle, pixels.get())) {
            log_leveled(LogLevel::discarded, "Sample1: %d %d %d %d\n", pixels[0], pixels[1], pixels[2], pixels[3]);
        }
    }
}

bool Renderer::rejected(char const* message) {
    log_at_level(LogLevel::warning)(message);
    return false;
}

bool Renderer::validate_render_buffer_parameters(PixelFormat, bool, gui::Size const* size, std::uint8_t) const {
    auto const empty = size->width == 0 || size->height == 0;
    if (empty) {
        log_warning("createRenderBuffer: zero size\n");
    }
    return !empty;
}

bool Renderer::instance_rendering(ShaderProgram const& program, UniversalRenderProgram const& universal_program, ShaderFlag attribute_flags) {
    if (has_flag(attribute_flags, ShaderFlag::static_object)) {
        return false;
    }
    if (!has_flag(attribute_flags, ShaderFlag::instanced) && (program.extended_options & 0x100) == 0) {
        return false;
    }
    if (!program.supports_instancing()) {
        return false;
    }
    if (!get_boolean(RendererBoolean::instancing)) {
        return false;
    }
    return universal_program.sort_order == SortOrder::opaque;
}

Renderer::~Renderer() {
    ASSERT(Renderer::instance() == this);
    Renderer::instance() = nullptr;
}

void Renderer::deinit() {
    release_renderer_light_state();
    display_modes().clear();
}

namespace {
constexpr std::int8_t MAXIMUM_DEFORM_VERTICES_STAGES = 3;

constexpr std::int8_t MAXIMUM_TEX_UNITS = 4;

constexpr std::uint8_t MAXIMUM_TC_MOD_STAGES = 4;

constexpr std::uint8_t last_deform_vertices_mode = 10;

constexpr std::uint32_t PASS_COUNT = 9;

constexpr std::uint32_t VARIANT_COUNT = 3;

enum class StageMessage : std::uint8_t {
    none,
    wave,
    autosprite,
    autosprite2,
    plant,
    tree_it,
    not_implemented,
};

constexpr std::array<StageMessage, 11> LATER_STAGE_MESSAGES = {
    StageMessage::wave,  StageMessage::none,           StageMessage::autosprite,      StageMessage::autosprite2,
    StageMessage::autosprite, StageMessage::none,      StageMessage::plant,           StageMessage::not_implemented,
    StageMessage::not_implemented, StageMessage::tree_it, StageMessage::tree_it,
};

bool check_later_deform_vertices_stage(std::uint8_t mode) {
    auto const message = mode > last_deform_vertices_mode ? StageMessage::not_implemented : LATER_STAGE_MESSAGES[mode];
    switch (message) {
    case StageMessage::none:
        return true;
    case StageMessage::wave:
        log_warning("Cannot create shader: DeformVertices wave allowed only as first stage\n");
        return false;
    case StageMessage::autosprite:
        log_warning("Cannot create shader: DeformVertices autosprite allowed only as first stage\n");
        return false;
    case StageMessage::autosprite2:
        log_warning("Cannot create shader: DeformVertices autosprite2 allowed only as first stage\n");
        return false;
    case StageMessage::plant:
        log_warning("Cannot create shader: DeformVertices plant allowed only as first stage\n");
        return false;
    case StageMessage::tree_it:
        log_warning("Cannot create shader: DeformVertices Tree It mode allowed only as first stage\n");
        return false;
    case StageMessage::not_implemented:
        log_warning("Cannot create shader: DeformVerticesMode %d not implemented yet\n", static_cast<std::uint32_t>(mode));
        return false;
    }
    return false;
}

std::uint16_t enabled_stages(ShaderProgramOption options) {
    std::uint16_t stages = has_flag(options, ShaderProgramOption::top_view_only) ? 2 : 7;
    if (has_flag(options, ShaderProgramOption::no_render)) {
        stages = stages & 0x6;
    }
    if (has_flag(options, ShaderProgramOption::no_editor_render)) {
        stages = stages & 0x1;
    }
    return stages;
}
}

SortOrder Renderer::universal_sort_order(ShaderProgram const& program, ShaderFlag conversion_flags) {
    if (has_flag(conversion_flags, ShaderFlag::screen_space) && !has_flag(conversion_flags, ShaderFlag::screen_space_sorting)) {
        return SortOrder::opaque;
    }
    if (program.render_path == RenderPath::diffuse_decal) {
        return SortOrder::opaque;
    }
    if ((static_cast<std::uint8_t>(program.extended_options) & 0x3) != 0) {
        return SortOrder::opaque;
    }
    if (program.sort_order != SortOrder::automatic) {
        return program.sort_order;
    }
    if (program.transparency_mode < TransparencyMode::transparency || program.transparency_mode > TransparencyMode::custom) {
        return SortOrder::opaque;
    }
    if (has_flag(program.options, ShaderProgramOption::fake_water_sort)) {
        return SortOrder::fake_water;
    }
    return has_flag(program.options, ShaderProgramOption::sort_without_depth_write) ? SortOrder::sort_without_depth_write : SortOrder::sort;
}

bool Renderer::can_create_shader(ShaderProgram const& program) {
    std::int32_t maximum_units = 0;
    get_integer(RendererInteger::maximum_texture_units, &maximum_units);
    auto const stage_count = program.deform_vertices_stage_count;
    if (stage_count > MAXIMUM_DEFORM_VERTICES_STAGES) {
        log_warning("Cannot create shader: too many deformvertices stages: %d\n", static_cast<std::int32_t>(stage_count));
        return false;
    }
    if (stage_count >= 1) {
        auto valid = true;
        auto const first_type = program.deform_vertices_stages[0].type;
        if (first_type > DeformVerticesType::tree_it_leaf || (first_type > DeformVerticesType::plant && first_type < DeformVerticesType::tree_it_tree)) {
            log_warning("Cannot create shader: DeformVerticesMode %d not implemented yet\n", static_cast<std::uint32_t>(first_type));
            valid = false;
        }
        for (std::int8_t stage = 1; stage < stage_count; ++stage) {
            if (!check_later_deform_vertices_stage(static_cast<std::uint8_t>(program.deform_vertices_stages[stage].type))) {
                valid = false;
            }
        }
        if (!valid) {
            return false;
        }
    }
    auto const unit_count = program.tex_unit_count;
    if (unit_count > MAXIMUM_TEX_UNITS || maximum_units < unit_count) {
        log_warning("Cannot create shader: %d texture units not supported\n", static_cast<std::int32_t>(unit_count));
        return false;
    }
    for (std::int8_t unit = 0; unit < unit_count; ++unit) {
        auto const stages = program.tex_units[unit].tc_mod_stage_count;
        if (stages > MAXIMUM_TC_MOD_STAGES) {
            log_warning("Cannot create shader: too many tcmod stages: %d\n", static_cast<std::uint32_t>(stages));
            return false;
        }
    }
    return true;
}

bool Renderer::convert_shader_program(JobState& job, ShaderProgram* program, Material* material, FilePath const& directory, ShaderFlag* flags,
                                      UniversalRenderProgram& universal_program) {
    auto const conversion_flags = *flags;
    auto const render_path = program->render_path;
    auto const decal = render_path == RenderPath::diffuse_decal;
    auto const multipass_path = render_path == RenderPath::forward || render_path == RenderPath::post_fx || render_path == RenderPath::screen || decal;
    auto const extended_options = program->extended_options;
    auto const created = can_create_shader(*program);
    if (!created) {
        job.add_error("Cannot create a shader from material");
        return created;
    }
    universal_program.sort_order = universal_sort_order(*program, conversion_flags);
    auto const transparent = program->transparency_mode >= TransparencyMode::transparency && program->transparency_mode <= TransparencyMode::custom;
    auto const blended = (extended_options & 0x3) == 0 && transparent;
    auto const multipass = multipass_path || universal_program.sort_order != SortOrder::opaque || blended;
    VertexAttributeArrays attributes;
    attributes.flags = *flags;
    attributes.allocate(attributes.position);
    if (program->transparency_mode == TransparencyMode::cutout || has_flag(program->options, ShaderProgramOption::alpha_test)) {
        attributes.flags |= ShaderFlag::cutout;
    }
    auto const lit = (extended_options & 0x3) == 0 && (program->color_source == ColorSource::constant_lighting ||
                                                       program->color_source == ColorSource::standard_lighting ||
                                                       program->color_source == ColorSource::bump_lighting);
    attributes.deformed = false;
    auto const options = program->options;
    RenderPassOptions const pass_options = {
        .render_path = render_path,
        .depth_pass = !has_flag(options, ShaderProgramOption::no_shadow_cast),
        .shadows = !has_flag(options, ShaderProgramOption::no_shadow_receive),
        .fog = !has_flag(options, ShaderProgramOption::no_fog),
        .blended = blended,
        .skinning = has_flag(conversion_flags, ShaderFlag::skinned),
        .multipass = multipass,
        .lod_cutout_fade = ((extended_options >> 7) & 1) != 0,
        .diffuse_decal = decal,
    };
    auto& content = job.content();
    auto const warning_flag = content.errors_as_warnings;
    content.errors_as_warnings = true;
    auto core = program->parse_shader_core(job, program->file_path, true, has_flag(options, ShaderProgramOption::pbr_metallic_workflow));
    content.errors_as_warnings = warning_flag;
    if (!core) {
        core = create_default_shader_core();
    }
    if (core) {
        core->analyse_registers(true);
    }
    if (multipass) {
        for (std::uint32_t pass = 0; pass < PASS_COUNT; ++pass) {
            auto const kind = static_cast<RenderPassKind>(pass);
            for (std::uint32_t shadow = 0; shadow < VARIANT_COUNT; ++shadow) {
                for (std::uint32_t fog = 0; fog < VARIANT_COUNT; ++fog) {
                    for (std::uint32_t light = 0; light < VARIANT_COUNT; ++light) {
                        if (!pass_options.variant_allowed(kind, shadow, fog, light, render_path, extended_options)) {
                            continue;
                        }
                        universal_program.add_pass(create_render_pass(job, program, core.get(), material, directory, kind, shadow,
                                                                      static_cast<FogOption>(fog), static_cast<LightOption>(light),
                                                                      universal_program, pass_options, attributes));
                    }
                }
            }
        }
    } else {
        if (pass_options.depth_pass) {
            universal_program.add_pass(create_render_pass(job, program, core.get(), material, directory, RenderPassKind::depth, 0, FogOption::none,
                                                          LightOption::ignore_lights, universal_program, pass_options, attributes));
        }
        if ((extended_options & 0x1) == 0) {
            universal_program.add_pass(create_render_pass(job, program, core.get(), material, directory, RenderPassKind::shadow_map, 0, FogOption::none,
                                                          LightOption::ignore_lights, universal_program, pass_options, attributes));
            if (render_path != RenderPath::depth_only && (extended_options & 0x2) == 0) {
                universal_program.add_pass(create_render_pass(job, program, core.get(), material, directory, RenderPassKind::deferred, 0,
                                                              FogOption::none, LightOption::ignore_lights, universal_program, pass_options, attributes));
            }
        }
    }
    universal_program.add_vertex_elements(attributes, flags);
    if (universal_program.sort_order != SortOrder::opaque) {
        attributes.flags |= ShaderFlag::sorted;
        if (attributes.blended_when_sorted) {
            attributes.flags |= ShaderFlag::blended;
        }
    }
    if (has_flag(*flags, ShaderFlag::sorted)) {
        attributes.flags |= ShaderFlag::position_dependent;
    }
    if (!lit) {
        attributes.flags |= ShaderFlag::unlit;
    }
    if (decal) {
        attributes.flags |= ShaderFlag::diffuse_decal;
    }
    if (pass_options.depth_pass) {
        attributes.flags |= ShaderFlag::depth_pass;
        if (attributes.deformed) {
            attributes.flags |= ShaderFlag::deformed;
        }
    }
    universal_program.flags = attributes.flags;
    if (has_flag(attributes.flags, ShaderFlag::cutout)) {
        universal_program.cutout_count = universal_program.cutout_count + 1;
    }
    universal_program.enabled_stages = 7;
    universal_program.enabled_stages = enabled_stages(program->options);
    return created;
}

namespace {
bool validate_bump_lighting(ShaderProgram const& program, std::vector<std::string>& errors) {
    std::vector<std::int32_t> bump_units;
    auto const count = program.tex_unit_count;
    for (std::int32_t index = 0; index < count; ++index) {
        if (program.tex_units[index].bump_mode != BumpMode::none) {
            bump_units.push_back(index);
        }
    }
    if (bump_units.empty()) {
        errors.emplace_back("Shader with bump lighting has no bump mode in any texture unit");
        return false;
    }
    if (bump_units.size() != 1) {
        errors.emplace_back(
            "Shader with bump lighting has more than one bump mode in the texture units. Only one texture unit with a bump mode is allowed.");
        return false;
    }
    auto const source = program.tex_units[bump_units[0]].source;
    if (source == TexUnitSource::none) {
        errors.emplace_back("Shader with bump lighting requires a texture map");
        return false;
    }
    if (source == TexUnitSource::cube_map) {
        errors.emplace_back("Shader with bump lighting and cubemap as bump map is not supported");
        return false;
    }
    return true;
}

void reset_generated_tex_coordinates(ShaderProgram& program) {
    auto const count = program.tex_unit_count;
    for (std::int32_t index = 0; index < count; ++index) {
        auto& unit = program.tex_units[index];
        if (unit.source == TexUnitSource::color_map || unit.source == TexUnitSource::none) {
            unit.set_tc_gen_base();
            unit.reset_tc_mod_stages();
        }
    }
}

bool is_identity_tc_mod_stage(TcModStage const& stage) {
    switch (stage.type) {
    case TcModType::rotate:
        return stage.parameters[0] == 0.0f;
    case TcModType::scale:
        return stage.parameters[0] == 1.0f && stage.parameters[1] == 1.0f;
    case TcModType::scroll:
    case TcModType::dynamic_scroll:
        return stage.parameters[0] == 0.0f && stage.parameters[1] == 0.0f;
    default:
        return false;
    }
}

void remove_identity_tc_mod_stages(ShaderProgram& program) {
    auto const count = program.tex_unit_count;
    for (std::int32_t unit_index = 0; unit_index < count; ++unit_index) {
        auto& unit = program.tex_units[unit_index];
        for (std::int32_t index = unit.tc_mod_stage_count - 1; index >= 0; --index) {
            if (is_identity_tc_mod_stage(*unit.tc_mod_stage(index))) {
                unit.remove_tc_mod_stage(index);
                break;
            }
        }
    }
}
}

bool Renderer::compile_pass_commands(JobState& job, Material* material, UniversalRenderProgram& program, RenderPass& pass, RendererShaderSetup& setup,
                                     ShaderSetupPass& pass_setup) {
    RenderProgram commands;
    auto const prepared = setup_pass_shader(job, material, program, pass, setup, &pass_setup, commands);
    if (prepared) {
        pass_setup.commands = std::move(commands);
    }
    return prepared;
}

void Renderer::add_matrix_request(std::int32_t, lowlevelshader::ProgramParameterBinding type, MatrixStateBit* request) {
    using lowlevelshader::ProgramParameterBinding;
    switch (type) {
    case ProgramParameterBinding::matrix_view_projection:
        *request |= MatrixStateBit::scene_view_projection;
        return;
    case ProgramParameterBinding::matrix_view:
        *request |= MatrixStateBit::scene_view;
        return;
    case ProgramParameterBinding::matrix_model_view_projection:
        *request |= MatrixStateBit::view_projection;
        return;
    case ProgramParameterBinding::matrix_model_view:
    case ProgramParameterBinding::matrix_model_view_row:
        *request |= MatrixStateBit::model_view;
        return;
    case ProgramParameterBinding::matrix_model_view_inverse:
        *request |= MatrixStateBit::inverse_transposed;
        return;
    case ProgramParameterBinding::matrix_inverse_transpose:
    case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
        *request |= MatrixStateBit::inverse_model_view;
        return;
    default:
        return;
    }
}

void Renderer::define_deferred_normal_factor(ShaderDefines&, ShaderDefines& fragment_defines) {
    auto const format = RenderOptions::instance().deferred_normal_format;
    double factor = 1.0;
    if (format == PixelFormat::rgba8) {
        factor = 255.100006103515625;
    } else if (format == PixelFormat::rgb10a2) {
        factor = 3.0999999046325684;
    } else if (format != PixelFormat::rgba16_float) {
        ASSERT(!"Unsupported deferred normal format");
    }
    std::string value;
    format_text(value, "%g", factor);
    fragment_defines.define_with_value("NL3D_DEFERRED_ALPHA_NORMAL_BIT_FACTOR", value);
}

bool Renderer::build_shader_resource_key(JobState& job, ShaderStage stage, FilePath const& path, ShaderDefines& defines, ShaderFlag const* flags,
                                         SharedResourceKey& key) {
    auto const shader_flags = *flags;
    std::string text;
    std::array<char, 100> count{};
    std::snprintf(count.data(), count.size(), "%d", static_cast<std::int32_t>(defines.values.size()));
    text.append(count.data());
    for (auto const& [name, value] : defines.values) {
        text.append("  ");
        text.append(name.data(), name.size());
        if (value.function_like) {
            text.push_back('(');
            auto const parameter_count = value.names.size();
            for (std::size_t index = 0; index < parameter_count; ++index) {
                text.append(value.names[index].data(), value.names[index].size());
                if (index + 1 < parameter_count) {
                    text.push_back(',');
                }
            }
            text.append(") ");
        }
        text.push_back(' ');
        auto const tokens = value.text();
        text.append(tokens.data(), tokens.size());
    }
    text.push_back(')');
    if (has_flag(shader_flags, ShaderFlag::debug)) {
        text.append("(debug)");
    }
    auto const& classes = renderer_resource_classes();
    auto const* type = stage != ShaderStage::vertex ? classes[1].name.data() : classes[0].name.data();
    return build_resource_key(job, key, type, text.size(), text.data(), path);
}

bool Renderer::validate_shader_program(ShaderProgram* program, std::vector<std::string>& errors) {
    std::int32_t maximum_tex_units = 0;
    get_integer(RendererInteger::maximum_texture_units, &maximum_tex_units);
    errors.clear();
    if ((program->options & ShaderProgramOption::any_reflection) == ShaderProgramOption::any_reflection) {
        errors.emplace_back("Shader has mutually exclusive bumpreflection and reflection");
        return false;
    }
    if (program->color_source == ColorSource::bump_lighting) {
        if (!validate_bump_lighting(*program, errors)) {
            return false;
        }
    } else if (has_flag(program->options, ShaderProgramOption::bump_reflection)) {
        errors.emplace_back("Shader with bumpreflection must have bumplighting");
        return false;
    }
    if (maximum_tex_units >= program->tex_unit_count) {
        return true;
    }
    errors.emplace_back();
    format_text(errors.back(), "Shader requires too many texture units '%d', this hardware only supports '%d'",
                static_cast<std::int32_t>(program->tex_unit_count), maximum_tex_units);
    return false;
}

void Renderer::prepare_shader_program(ShaderProgram* program) const {
    reset_generated_tex_coordinates(*program);
    remove_identity_tc_mod_stages(*program);
    if (program->transparency_mode == TransparencyMode::custom && program->source_blend_factor == BlendFactor::one &&
        program->destination_blend_factor == BlendFactor::zero) {
        program->set_opaque();
    }
}

bool Renderer::setup_source_shader(JobState& job, Material* material, UniversalRenderProgram& program, RendererShaderSetup& setup) {

    setup.flags = program.flags;
    setup.enabled_stages = program.enabled_stages;
    setup.sort_order = program.sort_order;
    setup.cutout_count = program.cutout_count;
    setup.vertex_format = program.vertex_format;
    setup.vertex_elements = program.vertex_elements;
    setup.reserve_passes(program.passes.size());
    auto created = true;
    for (auto const& pass : program.passes) {
        pump_job_progress(&job, false);
        auto* const pass_setup = setup.add_pass(pass->vertex_attribute_arrays.data(), pass->instance_attribute_arrays.data());
        pass_setup->set_flags(*pass);
        pass_setup->light_type = pass->light_type <= PassLightType::spot_shadow_cookie_light ? pass->light_type : PassLightType::none;
        if (pass->high_level_description.get() == nullptr && (pass->vertex_path.text.empty() || pass->fragment_path.text.empty())) {
            job.add_error("Renderer requires vertex and fragment shaders. Fixed function pipeline is not supported.");
            setup.remove_last_pass();
            created = false;
            break;
        }
        if (!compile_pass_commands(job, material, program, *pass, setup, *pass_setup)) {
            setup.remove_last_pass();
            created = false;
            break;
        }
    }
    setup.shrink_to_fit();
    return created;
}

bool Renderer::setup_program_shader(JobState& job, ShaderProgram* program, Material* material, FilePath const& directory, ShaderFlag* flags,
                                    std::int32_t maximum_bone_count, RendererShaderSetup& setup) {
    UniversalRenderProgram universal_program;
    universal_program.max_bone_count = maximum_bone_count;
    auto converted_flags = *flags;
    if (!convert_shader_program(job, program, material, directory, &converted_flags, universal_program)) {
        return false;
    }
    universal_program.finish();
    return setup_source_shader(job, material, universal_program, setup);
}

Renderer*& Renderer::instance() {
    static Renderer* renderer = nullptr;
    return renderer;
}

std::unique_ptr<Renderer>& Renderer::owned_instance() {
    static std::unique_ptr<Renderer> renderer;
    return renderer;
}

void Renderer::trigger_pending_frame() {
    auto expected = 0;
    std::atomic_ref{pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
}

namespace {

std::uint32_t absolute_difference(std::int32_t value, std::int32_t reference) {
    auto const difference = static_cast<std::uint32_t>(value) - static_cast<std::uint32_t>(reference);
    return static_cast<std::int32_t>(difference) < 0 ? 0u - difference : difference;
}

std::int32_t wrapped_absolute_difference(std::int32_t value, std::int32_t reference) {
    auto const difference = static_cast<std::uint32_t>(value) - static_cast<std::uint32_t>(reference);
    return static_cast<std::int32_t>(static_cast<std::int32_t>(difference) < 0 ? 0u - difference : difference);
}

struct SelectedBits {
    bool found = false;
    std::uint32_t bits = 0;
};

struct SelectedSize {
    bool found = false;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

struct SelectedRefresh {
    bool found = false;
    std::int32_t refresh_rate = 0;
};

struct ModeCandidates {
    std::vector<std::uint64_t> const* indices = nullptr;

    SelectedBits nearest_bits(std::uint32_t bits) const;
    SelectedSize nearest_size(std::uint32_t bits, gui::Size const& size) const;
    SelectedRefresh nearest_refresh_rate(std::uint32_t bits, SelectedSize const& size, std::int32_t refresh_rate) const;

    std::uint64_t count() const {
        return indices != nullptr ? indices->size() : display_modes().size();
    }

    std::uint64_t mode_index(std::uint64_t position) const {
        return indices != nullptr ? (*indices)[position] : position;
    }

    DisplayMode const& mode(std::uint64_t position) const {
        auto const index = mode_index(position);
        auto const& modes = display_modes();
        ASSERT_VECTOR_INDEX(index, modes.size());
        return modes[index];
    }
};

SelectedBits ModeCandidates::nearest_bits(std::uint32_t bits) const {
    auto found = false;
    std::uint32_t nearest = 0;
    std::int32_t nearest_difference = 0;
    for (std::uint64_t position = 0; position < count(); ++position) {
        auto const candidate = mode(position).bits_per_pixel;
        auto const difference = wrapped_absolute_difference(static_cast<std::int32_t>(candidate), static_cast<std::int32_t>(bits));
        if (found && difference >= nearest_difference) {
            continue;
        }
        if (candidate == bits) {
            return {.found = true, .bits = bits};
        }
        found = true;
        nearest_difference = difference;
        nearest = candidate;
    }
    return {.found = found, .bits = nearest};
}

SelectedSize ModeCandidates::nearest_size(std::uint32_t bits, gui::Size const& size) const {
    auto found = false;
    std::int32_t nearest_difference = 0;
    SelectedSize nearest;
    for (std::uint64_t position = 0; position < count(); ++position) {
        auto const& candidate = mode(position);
        if (candidate.bits_per_pixel != bits) {
            continue;
        }
        auto const difference = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(wrapped_absolute_difference(static_cast<std::int32_t>(candidate.height), size.height)) +
            static_cast<std::uint32_t>(wrapped_absolute_difference(static_cast<std::int32_t>(candidate.width), size.width)));
        if (found && difference >= nearest_difference) {
            continue;
        }
        nearest = {.found = true, .width = candidate.width, .height = candidate.height};
        if (difference == 0) {
            return nearest;
        }
        found = true;
        nearest_difference = difference;
    }
    nearest.found = found;
    return nearest;
}

bool same_shape(DisplayMode const& mode, std::uint32_t bits, SelectedSize const& size) {
    return mode.bits_per_pixel == bits && mode.width == size.width && mode.height == size.height;
}

SelectedRefresh ModeCandidates::nearest_refresh_rate(std::uint32_t bits, SelectedSize const& size, std::int32_t refresh_rate) const {
    auto found = false;
    std::int32_t nearest = 0;
    std::int32_t nearest_difference = 0;
    for (std::uint64_t position = 0; position < count(); ++position) {
        auto const& candidate = mode(position);
        if (!same_shape(candidate, bits, size)) {
            continue;
        }
        auto const candidate_rate = display_mode_refresh_rate(candidate);
        auto const difference = wrapped_absolute_difference(candidate_rate, refresh_rate);
        if (found && difference >= nearest_difference) {
            continue;
        }
        nearest_difference = difference;
        nearest = display_mode_refresh_rate(candidate);
        if (candidate_rate == refresh_rate) {
            return {.found = true, .refresh_rate = nearest};
        }
        found = true;
    }
    return {.found = found, .refresh_rate = nearest};
}

}

std::int64_t Renderer::find_display_mode(std::vector<std::uint64_t> const* indices, gui::Size const* size, std::int32_t bits_per_pixel,
                                         std::int32_t refresh_rate) const {
    ModeCandidates const candidates{.indices = indices};
    if (candidates.count() == 0) {
        return -1;
    }
    auto const bits = candidates.nearest_bits(static_cast<std::uint32_t>(bits_per_pixel));
    if (!bits.found) {
        return -1;
    }
    auto const shape = candidates.nearest_size(bits.bits, *size);
    if (!shape.found) {
        return -1;
    }
    auto const rate = candidates.nearest_refresh_rate(bits.bits, shape, refresh_rate);
    if (!rate.found) {
        return -1;
    }
    for (std::uint64_t position = 0; position < candidates.count(); ++position) {
        auto const& candidate = candidates.mode(position);
        if (same_shape(candidate, bits.bits, shape) && display_mode_refresh_rate(candidate) == rate.refresh_rate) {
            return static_cast<std::int64_t>(position);
        }
    }
    return -1;
}

ApplicationCallbackHandler* default_renderer_listener() {
    static ApplicationCallbackHandler listener;
    return &listener;
}

ApplicationCallbackHandler*& renderer_listener() {
    static ApplicationCallbackHandler* listener = default_renderer_listener();
    return listener;
}

void set_renderer_listener(ApplicationCallbackHandler* listener) {
    renderer_listener() = listener == nullptr ? default_renderer_listener() : listener;
}

std::int32_t find_nearest_size(std::vector<gui::Size> const& sizes, gui::Size const& size) {
    auto const count = static_cast<std::int32_t>(sizes.size());
    if (count < 1) {
        return -1;
    }
    auto nearest = -1;
    auto nearest_distance = 0;
    for (auto index = 0; index < count; ++index) {
        auto const& candidate = sizes[static_cast<std::size_t>(index)];
        if (candidate.width == size.width && candidate.height == size.height) {
            return index;
        }
        auto const distance = static_cast<std::int32_t>(absolute_difference(candidate.height, size.height) + absolute_difference(candidate.width, size.width));
        if (nearest == -1 || distance < nearest_distance) {
            nearest_distance = distance;
            nearest = index;
        }
    }
    return nearest;
}
}
