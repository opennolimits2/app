#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/engine.hpp"
#include "engine/entity_message.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/environment_parameters.hpp"
#include "engine/flags.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/light_environment_valid_bit.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/matrix_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace engine {
enum class RendererStateBit : std::uint8_t {
    shadow_matrices = 0x1,
    shadow_constants = 0x2,
    shadow_sample_offsets = 0x4,
    clip_plane = 0x8,
    projection = 0x10,
    view_world_position = 0x20,
    ndc_to_wincoord = 0x40,
};
}

template <>
inline constexpr bool is_flag_enum<engine::RendererStateBit> = true;

namespace engine {
struct ScreenTextureLayout {
    BackBufferSize viewport_state_size;
    BackBufferSize window_size;
    gui::Rect window_viewport;
    gui::Rect viewport_state_rectangle;
    gui::Rect screen_viewport;
};

struct ScreenTextureParameters {
    Vector4<float> scale_and_offset;
    Vector4<float> half_size_and_center;

    static ScreenTextureParameters& instance();
};

struct EntityMessageGetEntityParams : EntityMessage {
    EntityParameters const* parameters = nullptr;

    explicit EntityMessageGetEntityParams(GameObjectMessageType type) : EntityMessage(type) {
    }
};

struct EntityMessageGetObjectScale : EntityMessage {
    Vector3<float> scale;

    explicit EntityMessageGetObjectScale(GameObjectMessageType type) : EntityMessage(type) {
    }
};

struct SkyLighting {
    Vector3<float> sun_direction;
    Vector3<float> color_base;
    Vector3<float> color_gain;
    LightEnvironmentValidBit valid{};
};

Matrix4x4<float>& program_environment_scratch();
Matrix4x4<float>& program_environment_second_scratch();
std::int32_t frame_number();
Matrix4x4<float> const& previous_view_projection();
Vector4<float> const* program_environment_parameters();
Vector4<float>& ground_fog_parameters();
Vector4<float>& saved_ground_fog_parameters();
Vector4<float>& ground_fog_plane();
Vector4<float>& ground_fog_plane_world();
ScreenTextureLayout const& screen_texture_layout();
ScreenTextureLayout& mutable_screen_texture_layout();
inline bool screen_texture_parameters_dirty = false;
bool screen_texture_flipped();
void object_fade_environment(GameObject const* object, Vector4<float>* value);
[[noreturn]] void invalid_program_environment_state(std::int32_t state);
std::array<Vector4<float>, 2>& sun_light_colors();
Texture const* refraction_color_texture();
SkyLighting sky_lighting();
Vector3<float> camera_offset();
float& default_sky_light_factor();
std::int32_t soft_shadow_resolution();
std::int32_t& mutable_soft_shadow_resolution();
std::array<Vector4<float>, 4>& soft_shadow_offsets_constant();

void update_matrix_state(MatrixStateBit& request);

float* inverse_model_view_transposed_environment();
float* texture_projection_environment(std::int32_t* count);
void wave_environment(SineWaveParameters const& parameters, std::int32_t* count);
void wind_sway_environment(TreeWindParameters const& parameters, GameObject const* object, std::int32_t* count);
float* model_view_environment(std::int32_t* count);
void sun_position_environment(std::int32_t* count);
void sun_color_environment(GameObject const* object, std::int32_t* count);
float* clamped_custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count);
float* custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count);
float* linear_custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count);
float* view_projection_environment(std::int32_t* count);
void update_sun_light_colors();
void wind_wave_environment(PlantWindParameters const& parameters, GameObject const* object, std::span<Vector4<float>, 3> values);
void wind_object_environment(GameObject const* object, Vector4<float>* value);
float* soft_shadow_offsets();
float* entity_parameters_environment(EntityParameterRange const& parameters, GameObject const* object, std::int32_t* count);
void object_lod_fade_environment(GameObject const* object, Vector4<float>* value);
void object_lod_scale_environment(GameObject const* object, std::span<Vector4<float>, 2> values);
void billboard_axes_environment(GameObject const* object, std::span<Vector4<float>, 2> values);
void wind_bend_environment(PlantWindParameters const& parameters, GameObject const* object, std::span<Vector4<float>, 3> values);
void update_screen_texture_parameters();
void set_depth_range(bool enabled, float near, float far);
inline std::uint16_t packed_fade_value = 0;
void set_packed_fade_parameters(std::uint16_t packed);
float* program_environment_state(std::int32_t state, EnvironmentParameters const& parameters, GameObject const* object, std::int32_t* count);

RendererStateBit& renderer_state_bits();

}
