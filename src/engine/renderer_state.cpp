#include "engine/renderer_light_state.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/texture.hpp"
#include "engine/transparent_queue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

namespace {

constexpr Vector4<float> HOMOGENEOUS_ORIGIN = {.x = 0, .y = 0, .z = 0, .w = 1};
constexpr Vector4<float> NEGATIVE_ORIGIN = {.x = 0, .y = 0, .z = 0, .w = -1};
constexpr Matrix4x4<float> IDENTITY_MATRIX = {.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}};
constexpr std::size_t LIGHT_TEXTURE_SLOT = 14;

struct LightEnvironment {
    std::array<Vector4<float>, 4> vectors = {HOMOGENEOUS_ORIGIN, HOMOGENEOUS_ORIGIN, HOMOGENEOUS_ORIGIN, HOMOGENEOUS_ORIGIN};
    LightEnvironmentFlags flags;
};

LightEnvironment& light_environment() {
    static LightEnvironment environment;
    return environment;
}

Vector4<float>& view_world_position() {
    static Vector4<float> position = HOMOGENEOUS_ORIGIN;
    return position;
}

}

MatrixState MatrixState::initial() {
    MatrixState state;
    state.valid_bits = {};
    state.model_view_is_similarity = true;
    state.camera_position = HOMOGENEOUS_ORIGIN;
    state.right = {};
    state.up = {};
    state.model_view = IDENTITY_MATRIX;
    state.view_projection = IDENTITY_MATRIX;
    state.inverse_model_view = IDENTITY_MATRIX;
    state.inverse_model_view_transposed = IDENTITY_MATRIX;
    state.model = IDENTITY_MATRIX;
    return state;
}

std::shared_ptr<Texture const>& bound_light_texture() {
    return RendererLightState::instance().global_textures[LIGHT_TEXTURE_SLOT];
}

Texture const* refraction_color_texture() {
    return RendererLightState::instance().global_textures[1].get();
}

std::array<RendererLight const*, 3>& current_lights() {
    static std::array<RendererLight const*, 3> lights = {};
    return lights;
}

bool& cube_capture_renders_color() {
    return RendererStaticFlags::instance().cube_capture_renders_color;
}

bool depth_range_zero_to_one() {
    return RendererStaticFlags::instance().depth_range_zero_to_one;
}

bool texture_origin_upper_left() {
    return RendererStaticFlags::instance().texture_origin_upper_left;
}

bool half_texel_offset() {
    return RendererStaticFlags::instance().half_texel_offset;
}

bool screen_texture_flipped() {
    return RendererStaticFlags::instance().texture_origin_upper_left;
}

std::vector<DisplayMode>& display_modes() {
    static std::vector<DisplayMode> modes;
    return modes;
}

std::int32_t& renderer_object_count() {
    static std::int32_t count = 0;
    return count;
}

std::uint32_t& shadow_gpu_count() {
    static std::uint32_t parameter = 1;
    return parameter;
}

std::array<SharedResourceClass, 2>& renderer_resource_classes() {
    static std::array<SharedResourceClass, 2> classes;
    return classes;
}

SceneMatrixState& SceneMatrixState::instance() {
    static SceneMatrixState state = [] {
        SceneMatrixState initial;
        initial.matrices = MatrixState::initial();
        initial.projection = IDENTITY_MATRIX;
        initial.previous_view_projection = IDENTITY_MATRIX;
        initial.previous_view_projection_transposed = IDENTITY_MATRIX;
        initial.matrices.projection_only = false;
        initial.matrices.camera_relative = false;
        return initial;
    }();
    return state;
}

Matrix4x4<float> const& previous_view_projection() {
    return SceneMatrixState::instance().previous_view_projection;
}

std::array<Vector4<float>, 32>& mutable_program_environment_parameters() {
    static std::array<Vector4<float>, 32> parameters = {};
    return parameters;
}

Vector4<float> const* program_environment_parameters() {
    return mutable_program_environment_parameters().data();
}

Vector4<float>& mutable_clip_plane_state() {
    static Vector4<float> plane = {};
    return plane;
}

Vector4<float>& mutable_fade_uniform() {
    static Vector4<float> uniform = {};
    return uniform;
}

std::array<Vector4<float>, 12>& mutable_shadow_matrices_state() {
    static std::array<Vector4<float>, 12> state = {};
    return state;
}

std::array<Vector4<float>, 3>& mutable_shadow_consts_state() {
    static std::array<Vector4<float>, 3> state = {};
    return state;
}

std::array<Vector4<float>, 4>& light_environment_vectors() {
    return light_environment().vectors;
}

Vector4<float>& mutable_light_position_state() {
    return light_environment().vectors[0];
}

SkyLighting sky_lighting() {
    auto const& environment = light_environment();
    auto const& sun = environment.vectors[1];
    auto const& base = environment.vectors[2];
    auto const& gain = environment.vectors[3];
    return {
        .sun_direction = {.x = sun.x, .y = sun.y, .z = sun.z},
        .color_base = {.x = base.x, .y = base.y, .z = base.z},
        .color_gain = {.x = gain.x, .y = gain.y, .z = gain.z},
        .valid = environment.flags.valid,
    };
}

LightEnvironmentFlags& light_environment_flag_bytes() {
    return light_environment().flags;
}

LightEnvironmentValidBit& light_environment_valid() {
    return light_environment().flags.valid;
}

Vector3<float> camera_offset() {
    auto const& position = view_world_position();
    return {.x = position.x, .y = position.y, .z = position.z};
}

Vector4<float>& mutable_camera_offset() {
    return view_world_position();
}

std::int32_t& mutable_soft_shadow_resolution() {
    static std::int32_t resolution = 0;
    return resolution;
}

std::int32_t soft_shadow_resolution() {
    return mutable_soft_shadow_resolution();
}

RendererStateBit& renderer_state_bits() {
    static RendererStateBit bits = RendererStateBit{};
    return bits;
}

Vector4<float>& ground_fog_parameters() {
    static Vector4<float> parameters = {};
    return parameters;
}

Vector4<float>& saved_ground_fog_parameters() {
    static Vector4<float> parameters = {};
    return parameters;
}

Vector4<float>& ground_fog_plane() {
    static Vector4<float> plane = {.x = 0, .y = 1, .z = 0, .w = 0};
    return plane;
}

Vector4<float>& ground_fog_plane_world() {
    static Vector4<float> plane = {.x = 0, .y = 1, .z = 0, .w = 0};
    return plane;
}

float& default_sky_light_factor() {
    static float factor = 1.0f;
    return factor;
}

ScreenTextureLayout& mutable_screen_texture_layout() {
    static ScreenTextureLayout layout;
    return layout;
}

ScreenTextureLayout const& screen_texture_layout() {
    return mutable_screen_texture_layout();
}

TransparentIndexCursor& transparent_index_cursor() {
    static TransparentIndexCursor cursor;
    return cursor;
}

std::array<Vector4<float>, 4>& soft_shadow_offsets_constant() {
    static std::array<Vector4<float>, 4> offsets = {};
    return offsets;
}

std::array<Vector4<float>, 2>& sun_light_colors() {
    static std::array<Vector4<float>, 2> colors = {};
    return colors;
}

Matrix4x4<float>& program_environment_scratch() {
    static Matrix4x4<float> scratch = {};
    return scratch;
}

Matrix4x4<float>& program_environment_second_scratch() {
    static Matrix4x4<float> scratch = {};
    return scratch;
}

}

namespace engine {

Vector4<float> const& view_world_pos_state() {
    return view_world_position();
}

Vector4<float> const& light_position_state() {
    return mutable_light_position_state();
}

std::array<Vector4<float>, 4> const& proj_state() {
    return SceneMatrixState::instance().projection.columns;
}

std::array<Vector4<float>, 4> const& view_proj_state() {
    return SceneMatrixState::instance().view_projection_state;
}

Vector4<float> const& clip_plane_state() {
    return mutable_clip_plane_state();
}

Vector4<float> const& fade_uniform() {
    return mutable_fade_uniform();
}

std::array<Vector4<float>, 12> const& shadow_matrices_state() {
    return mutable_shadow_matrices_state();
}

std::array<Vector4<float>, 3> const& shadow_consts_state() {
    return mutable_shadow_consts_state();
}

bool& viewport_y_flipped() {
    return RendererStaticFlags::instance().texture_origin_upper_left;
}

FullscreenMode& window_fullscreen_mode() {
    return RendererStaticFlags::instance().window_fullscreen_mode;
}

bool& front_face_clockwise() {
    return RendererStaticFlags::instance().front_face_clockwise;
}

FrameLatencyMode& frame_latency_mode() {
    return RendererStaticFlags::instance().frame_latency_mode;
}

BackBufferSize& viewport_state_size() {
    return mutable_screen_texture_layout().viewport_state_size;
}

ViewportRectangle& window_viewport() {
    return mutable_screen_texture_layout().window_viewport;
}

ViewportRectangle& viewport_state_rectangle() {
    return mutable_screen_texture_layout().viewport_state_rectangle;
}

BackBufferSize& back_buffer_size() {
    static BackBufferSize size;
    return size;
}

ViewportRectangle& viewport_cache() {
    static ViewportRectangle viewport;
    return viewport;
}

Vector4<float>& scaled_sky_color_gain() {
    static Vector4<float> gain = NEGATIVE_ORIGIN;
    return gain;
}

Vector4<float>& scaled_sky_color_base() {
    static Vector4<float> base = NEGATIVE_ORIGIN;
    return base;
}

Vector2<float>& reflection_cube_map_mip_parameters() {
    static Vector2<float> parameters = {};
    return parameters;
}

std::uint64_t& generated_index_first() {
    return transparent_index_read_positions[0];
}

std::uint64_t& generated_index_end() {
    return transparent_index_read_positions[1];
}

std::uint32_t& rendered_frame_count() {
    static std::uint32_t count = 0;
    return count;
}

}

namespace engine::gui {

Rect const& gui_viewport_state() {
    return viewport_cache();
}

}
