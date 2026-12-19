#include "engine/program_environment.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/depth_range.hpp"
#include "engine/engine.hpp"
#include "engine/entity_message_get_object_lod_scale_params.hpp"
#include "engine/fog.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/projection.hpp"
#include "engine/quaternion.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/text_format.hpp"
#include "engine/unit_interval.hpp"
#include "engine/view_level_of_detail.hpp"
#include "engine/waveform.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace engine {
namespace {
std::int32_t cached_soft_shadow_resolution = 0;
constexpr auto FULL_TURN = 6.28318548f;

constexpr std::array<Vector4<float>, 4> SOFT_SHADOW_KERNEL = {{
    {0.754288f, 0.041896f, -0.480471f, -1.350947f},
    {0.298887f, 1.333319f, -0.828535f, 1.093301f},
    {-0.729832f, -0.035367f, 1.221781f, 0.934101f},
    {1.215387f, -0.931775f, -1.431474f, -0.75336f},
}};

constexpr auto SMALLEST_DIVISOR = 0x1p-22f;

float* scratch_data() {
    return &program_environment_scratch().columns[0].x;
}

float* constant_data(Vector4<float> const& constant) {
    return const_cast<float*>(&constant.x);
}

float sine_of_cycle(float cycle) {
    auto const fraction = cycle - std::floor(cycle);
    auto const index = static_cast<std::uint32_t>(static_cast<std::int32_t>(fraction * 1024.0f)) & 0x3ffu;
    return WaveformTableStorage::instance().sine[index];
}

EntityMessageGetObjectLodScaleParams lod_scale_params_message() {
    return {GameObjectMessageType::lod_scale, 1000.0f, 2000.0f};
}

void set_identity_rows(Matrix4x4<float>& matrix) {
    matrix.columns[0] = {.x = 1, .y = 0, .z = 0, .w = 0};
    matrix.columns[1] = {.x = 0, .y = 1, .z = 0, .w = 0};
    matrix.columns[2] = {.x = 0, .y = 0, .z = 1, .w = 0};
}

}

float* inverse_model_view_transposed_environment() {
    auto& state = SceneMatrixState::instance().matrices;
    if (has_flag(state.valid_bits, MatrixStateBit::inverse_transposed)) {
        return &state.inverse_model_view_transposed.columns[0].x;
    }
    auto bits = state.valid_bits;
    if (!has_flag(bits, MatrixStateBit::inverse_model_view)) {
        if (state.model_view_is_similarity) {
            state.model_view.invert_similarity_into(state.inverse_model_view);
        } else {
            invert_matrix4x4_dispatched(state.model_view, state.inverse_model_view);
        }
        bits = state.valid_bits | MatrixStateBit::inverse_model_view;
    }
    transpose_matrix4x4(state.inverse_model_view, state.inverse_model_view_transposed);
    state.valid_bits = bits | MatrixStateBit::inverse_transposed;
    return &state.inverse_model_view_transposed.columns[0].x;
}

float* texture_projection_environment(std::int32_t* count) {
    *count = 4;
    auto texel_offset = Vector2<float>{.x = 0.5f, .y = 0.5f};
    auto vertical_scale = 0.5f;
    if (texture_origin_upper_left()) {
        vertical_scale = -0.5f;
        auto const* texture = refraction_color_texture();
        if (half_texel_offset() && texture != nullptr) {
            texel_offset = {
                .x = 0.5f / static_cast<float>(texture->size.width) + 0.5f,
                .y = 0.5f / static_cast<float>(texture->size.height) + 0.5f,
            };
        }
    }
    auto& scratch = program_environment_scratch();
    scratch.columns = {{
        {0.5f, 0, 0, 0},
        {0, vertical_scale, 0, 0},
        {0, 0, 0, 0},
        {texel_offset.x, texel_offset.y, 1, 0},
    }};
    auto request = MatrixStateBit::view_projection;
    update_matrix_state(request);
    concatenate_matrix4x4_dispatched(scratch, MatrixState::current()->view_projection, scratch);
    transpose_matrix4x4(scratch, scratch);
    return scratch_data();
}

void wave_environment(SineWaveParameters const& parameters, std::int32_t* count) {
    *count = 1;
    auto const amplitude = parameters.amplitude;
    auto const time = shader_time;
    auto& value = program_environment_scratch().columns[0];
    value.x = time;
    if (amplitude == 0) {
        value.y = 0;
        value.z = 0;
        value.w = 0;
        return;
    }
    auto const angle = (parameters.frequency * time + parameters.phase) * FULL_TURN;
    value.y = amplitude * std::sin(angle);
    value.z = amplitude * std::cos(angle);
    value.w = 0;
}

void wind_sway_environment(TreeWindParameters const& parameters, GameObject const* object, std::int32_t* count) {
    *count = 3;
    auto& scratch = program_environment_scratch();
    auto intensity = parameters.swing;
    if (object != nullptr) {
        auto const& attenuation = ViewLevelOfDetail::current();
        auto const delta_x = attenuation.position.x - object->bounding_box.center.x;
        auto const delta_y = attenuation.position.y - object->bounding_box.center.y;
        auto const delta_z = attenuation.position.z - object->bounding_box.center.z;
        auto const distance_squared = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
        auto const rising = distance_squared * attenuation.distance_scale + attenuation.distance_bias;
        auto const falling = -distance_squared * attenuation.distance_scale - attenuation.distance_bias;
        auto const product = rising * falling;
        intensity = intensity * clamp_to_unit_interval(product * parameters.distance_falloff + 1.0f);
    }
    scratch.columns[0] = wind_wave_vector() * intensity;
    scratch.columns[1] = wind_wave_phases();
    scratch.columns[2] = previous_wind_wave_phases;
}

float* model_view_environment(std::int32_t* count) {
    *count = 3;
    auto const& state = SceneMatrixState::instance().matrices;
    ASSERT(has_flag(state.valid_bits, MatrixStateBit::model_view));
    transpose_matrix4x4(state.model_view, program_environment_scratch());
    return scratch_data();
}

void sun_position_environment(std::int32_t* count) {
    *count = 1;
    auto& value = program_environment_scratch().columns[0];
    value.w = 1;
    auto const& offset = camera_offset();
    if (!SceneMatrixState::instance().matrices.projection_only) {
        value.x = offset.x;
        value.y = offset.y;
        value.z = offset.z;
        return;
    }
    auto const& direction = sky_lighting().sun_direction;
    value.x = direction.x * 1000.0f + offset.x;
    value.y = direction.z * 1000.0f + offset.y;
    value.z = direction.y * 1000.0f + offset.z;
}

void sun_color_environment(GameObject const* object, std::int32_t* count) {
    *count = 1;
    auto& value = program_environment_scratch().columns[0];
    auto const& lighting = sky_lighting();
    if (!has_flag(lighting.valid, LightEnvironmentValidBit::enabled)) {
        value.z = 0;
        value.x = 0;
        value.y = 0;
        value.w = 1;
        return;
    }
    auto const intensity = clamp_to_unit_interval(lighting.sun_direction.y);
    auto const factor = object == nullptr ? default_sky_light_factor() : object->sky_light_factor;
    auto const red = lighting.color_gain.x * intensity + lighting.color_base.x;
    auto const green = lighting.color_gain.y * intensity + lighting.color_base.y;
    value.x = red * factor;
    value.y = green * factor;
    auto const blue = intensity * lighting.color_gain.z + lighting.color_base.z;
    value.z = factor * blue;
    value.w = 1;
}

float* clamped_custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count) {
    *count = 1;
    auto& value = program_environment_scratch().columns[0];
    if (object == nullptr || !object->custom_parameter(parameters.color, value)) {
        value = {.x = 0, .y = 0, .z = 0, .w = 1};
        return scratch_data();
    }
    value = {
        .x = clamp_to_unit_interval(value.x),
        .y = clamp_to_unit_interval(value.y),
        .z = clamp_to_unit_interval(value.z),
        .w = clamp_to_unit_interval(value.w),
    };
    return scratch_data();
}

float* custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count) {
    *count = 1;
    auto& value = program_environment_scratch().columns[0];
    if (object == nullptr || !object->custom_parameter(parameters.color, value)) {
        value = {.x = 0, .y = 0, .z = 0, .w = 1};
    }
    return scratch_data();
}

float* linear_custom_parameter_environment(EntityColorParameters const& parameters, GameObject const* object, std::int32_t* count) {
    *count = 1;
    auto& value = program_environment_scratch().columns[0];
    if (object == nullptr || !object->custom_parameter(parameters.color, value)) {
        value = {.x = 0, .y = 0, .z = 0, .w = 1};
        return scratch_data();
    }
    value.x = srgb_to_linear(clamp_to_unit_interval(value.x));
    value.y = srgb_to_linear(clamp_to_unit_interval(value.y));
    value.z = srgb_to_linear(clamp_to_unit_interval(value.z));
    value.w = clamp_to_unit_interval(value.w);
    return scratch_data();
}

float* view_projection_environment(std::int32_t* count) {
    *count = 4;
    auto request = MatrixStateBit::view_projection;
    update_matrix_state(request);
    transpose_matrix4x4(MatrixState::current()->view_projection, program_environment_scratch());
    return scratch_data();
}

void update_sun_light_colors() {
    auto& colors = sun_light_colors();
    auto const& lighting = sky_lighting();
    if (!has_flag(lighting.valid, LightEnvironmentValidBit::enabled)) {
        colors = {};
        return;
    }
    auto const intensity = clamp_to_unit_interval(lighting.sun_direction.y);
    colors[0] = {
        .x = lighting.color_gain.x * intensity,
        .y = lighting.color_gain.y * intensity,
        .z = intensity * lighting.color_gain.z,
        .w = 0,
    };
    colors[1] = {.x = lighting.color_base.x, .y = lighting.color_base.y, .z = lighting.color_base.z, .w = 0};
}

void wind_wave_environment(PlantWindParameters const& parameters, GameObject const*, std::span<Vector4<float>, 3> values) {
    auto const& direction = wind_direction();
    auto const& secondary = wind_secondary_direction();
    auto const strength = parameters.strength;
    values[0] = Vector4<float>{.x = direction.x, .y = direction.y, .z = secondary.x, .w = secondary.y} * strength;
    auto const wave = [&](float time, Vector4<float>& value) {
        auto const phase = parameters.frequency * time;
        value.x = phase;
        value.y = phase * 0.75f + 0.2f;
        auto const doubled = phase + phase;
        value.z = doubled;
        value.w = doubled;
    };
    wave(wind_time(), values[1]);
    wave(previous_wind_time, values[2]);
}

void wind_object_environment(GameObject const* object, Vector4<float>* value) {
    value->x = wind_time();
    auto const& direction = wind_direction();
    value->y = static_cast<float>(static_cast<double>(direction.x) * 0.5 + static_cast<double>(direction.y) * 0.5);
    if (object == nullptr || has_flag(object->flags, GameObjectFlag::ignored_by_wind_scaling)) {
        value->z = 1;
        value->w = 1;
        return;
    }
    auto const& axis = object->world.rows[0];
    auto const squared = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    auto const inverse = fast_inverse_square_root(squared);
    value->z = 1 / inverse;
    value->w = inverse;
}

float* soft_shadow_offsets() {
    auto& offsets = soft_shadow_offsets_constant();
    auto const resolution = soft_shadow_resolution();
    auto& cached = cached_soft_shadow_resolution;
    if (resolution == cached) {
        return &offsets[0].x;
    }
    cached = resolution;
    auto scale = 0.0f;
    if (resolution != 0) {
        scale = 2.0f / (static_cast<float>(static_cast<std::uint32_t>(resolution)) * 1.431474f);
    }
    for (std::size_t index = 0; index < offsets.size(); ++index) {
        offsets[index] = SOFT_SHADOW_KERNEL[index] * scale;
    }
    return &offsets[0].x;
}

float* entity_parameters_environment(EntityParameterRange const& parameters, GameObject const* object, std::int32_t* count) {
    if (object != nullptr) {
        EntityMessageGetEntityParams message{GameObjectMessageType::shader_parameters};
        const_cast<GameObject*>(object)->handle_message(&message);
        auto const* entity = message.parameters;
        if (entity != nullptr) {
            auto const first = parameters.first;
            auto supplied = parameters.count;
            auto const available = static_cast<std::uint32_t>(entity->values.size());
            if (static_cast<std::uint64_t>(supplied) + first > available) {
                if (first >= available) {
                    program_environment_scratch().columns[0] = {};
                    *count = 1;
                    return scratch_data();
                }
                supplied = available - first;
            }
            *count = static_cast<std::int32_t>(supplied);
            return constant_data(entity->values[first]);
        }
    }
    program_environment_scratch().columns[0] = {};
    *count = 1;
    return scratch_data();
}

void object_lod_fade_environment(GameObject const* object, Vector4<float>* value) {
    auto message = lod_scale_params_message();
    if (object == nullptr || !const_cast<GameObject*>(object)->handle_message(&message)) {
        *value = {.x = 1, .y = 0, .z = 0, .w = 0};
        return;
    }
    Vector3<float> translation;
    object->root_translation(translation);
    auto const& offset = camera_offset();
    auto const delta_x = translation.x - offset.x;
    auto const delta_y = translation.y - offset.y;
    auto const delta_z = translation.z - offset.z;
    auto const distance_squared = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
    auto const& attenuation = ViewLevelOfDetail::current();
    auto const attenuated = attenuation.distance_scale * distance_squared + attenuation.distance_bias;
    auto const distance = message.attenuated ? attenuated : distance_squared;
    auto const near_squared = message.near * message.near;
    auto const far_squared = message.far * message.far;
    auto const range = far_squared - near_squared;
    auto fade = 0.0f;
    if (range > 0) {
        auto const inverse = 1.0f / range;
        auto const faded = -inverse * distance + far_squared * inverse;
        auto const limited = std::fmin(faded, 1.0f);
        fade = faded > 0 ? limited : 0.0f;
    } else {
        fade = distance < near_squared ? 1.0f : 0.0f;
    }
    value->x = fade;
    value->z = 0;
    value->w = 0;
    value->y = 0;
}

void object_lod_scale_environment(GameObject const* object, std::span<Vector4<float>, 2> values) {
    auto& first = values[0];
    auto message = lod_scale_params_message();
    auto scale = 0.0f;
    auto bias = 1.0f;
    if (object != nullptr && const_cast<GameObject*>(object)->handle_message(&message)) {
        auto const near_squared = message.near * message.near;
        auto const far_squared = message.far * message.far;
        auto const range = far_squared - near_squared;
        if (range > 0) {
            scale = -1.0f / range;
            bias = far_squared * -scale;
        } else {
            scale = 0;
            bias = 1;
        }
        if (message.attenuated) {
            auto const& attenuation = ViewLevelOfDetail::current();
            first.x = scale * attenuation.distance_scale;
            bias = attenuation.distance_bias * scale + bias;
        } else {
            first.x = scale;
        }
    } else {
        first.x = scale;
    }
    first.y = bias;
    first.z = 0;
    first.w = 0;
    auto const& offset = camera_offset();
    values[1] = {.x = offset.x, .y = offset.y, .z = offset.z, .w = 1};
}

void billboard_axes_environment(GameObject const* object, std::span<Vector4<float>, 2> values) {
    auto request = MatrixStateBit::camera_axes;
    update_matrix_state(request);
    auto const* matrices = MatrixState::current();
    auto& up = values[0];
    auto& right = values[1];
    auto const angle = object == nullptr ? 0.0f : object->rotation_angle();
    if (object == nullptr || angle == 0) {
        up.x = matrices->up.x;
        up.y = matrices->up.y;
        up.z = matrices->up.z;
        right.x = matrices->right.x;
        right.y = matrices->right.y;
        right.z = matrices->right.z;
        up.w = 0x1p-10f;
        right.w = 0x1p24f;
        return;
    }
    Vector3<float> axis;
    cross_dispatched(matrices->up, matrices->right, axis);
    axis = normalized(axis);
    auto const half_angle = angle * 0.5f;
    auto const sine = std::sin(half_angle);
    auto const cosine = std::cos(half_angle);
    Quaternion<float> const rotation{.x = sine * axis.x, .y = sine * axis.y, .z = sine * axis.z, .w = cosine};
    Matrix4x4<float> matrix;
    rotation.to_matrix4x4(matrix);
    Vector3<float> rotated_up;
    rotate_vector_matrix4x4_dispatched(matrix, matrices->up, rotated_up);
    Vector3<float> rotated_right;
    rotate_vector_matrix4x4_dispatched(matrix, matrices->right, rotated_right);
    up.x = rotated_up.x;
    up.y = rotated_up.y;
    up.z = rotated_up.z;
    right.x = rotated_right.x;
    right.y = rotated_right.y;
    right.z = rotated_right.z;
    up.w = 0x1p-10f;
    right.w = 0x1p24f;
}

void wind_bend_environment(PlantWindParameters const& parameters, GameObject const* object, std::span<Vector4<float>, 3> values) {
    auto& first = values[0];
    Vector3<float> translation;
    auto inverse_xx = 1.0f;
    auto inverse_xz = 0.0f;
    auto inverse_yx = 0.0f;
    auto inverse_yz = 0.0f;
    auto inverse_zx = 0.0f;
    auto inverse_zz = 1.0f;
    if (object != nullptr) {
        object->root_translation(translation);
        auto const& row = object->world.rows[1];
        first = {.x = row[0], .y = row[1], .z = row[2], .w = row[3]};
        if (!object->inverse_world_ready()) {
            object->update_inverse_world();
        }
        auto const& inverse = object->inverse_world.rows;
        inverse_xx = inverse[0][0];
        inverse_xz = inverse[0][2];
        inverse_yx = inverse[1][0];
        inverse_yz = inverse[1][2];
        inverse_zx = inverse[2][0];
        inverse_zz = inverse[2][2];
    } else {
        translation = {};
        first = {.x = 0, .y = 1, .z = 0, .w = 0};
    }
    auto const offsets = Vector4<float>{.x = 0.9259769916534424f, .y = 1.5133470296859741f, .z = 2.0347721576690674f, .w = 3.9015729427337646f} * translation.x +
                         Vector4<float>{.x = 0.9158999919891357f, .y = -1.31577730178833f, .z = 1.9019969701766968f, .w = -3.6131136417388916f} * translation.z;
    auto const strength = parameters.strength;
    auto const bend = [&](float time, Vector4<float>& value) {
        auto const phase = parameters.frequency * time;
        auto const first_sine = sine_of_cycle(phase + offsets.x);
        auto const second_sine = sine_of_cycle(phase * 0.75f + offsets.y + 0.2f);
        auto const third_sine = sine_of_cycle(2.0f * phase + offsets.z);
        auto const fourth_sine = sine_of_cycle(2.0f * phase + offsets.w);
        auto const& direction = wind_direction();
        auto const& secondary = wind_secondary_direction();
        auto along = second_sine * 0.35f;
        along = first_sine * 0.44f + along;
        along = third_sine * 0.16f + along;
        along = fourth_sine * 0.05f + along;
        along = (along * direction.x + secondary.x) * strength;
        auto across = second_sine * -0.51f;
        across = first_sine * -0.27f + across;
        across = third_sine * 0.19f + across;
        across = fourth_sine * -0.03f + across;
        across = (across * direction.y + secondary.y) * strength;
        value.x = inverse_xx * along + inverse_xz * across;
        value.y = inverse_yx * along + inverse_yz * across;
        value.z = inverse_zx * along + inverse_zz * across;
    };
    bend(wind_time(), values[1]);
    values[1].w = translation.y;
    bend(previous_wind_time, values[2]);
    values[2].w = 0;
}

void update_screen_texture_parameters() {
    renderer_state_bits() |= RendererStateBit::ndc_to_wincoord;
    auto const& layout = screen_texture_layout();
    auto& parameters = ScreenTextureParameters::instance();
    screen_texture_parameters_dirty = false;
    auto const& viewport_size = layout.viewport_state_size;
    auto const& window_size = layout.window_size;
    if (viewport_size.width < 1 || viewport_size.height < 1 || window_size.width < 1 || window_size.height < 1 ||
        layout.viewport_state_rectangle.width < 1 || layout.viewport_state_rectangle.height <= 0) {
        parameters.scale_and_offset = {};
        parameters.half_size_and_center = {};
        return;
    }
    auto const flipped = screen_texture_flipped();
    auto const width = window_size.width;
    auto const height = window_size.height;
    auto const& texture = layout.window_viewport;
    auto const& screen = layout.screen_viewport;
    auto const screen_y = flipped ? height - (screen.y + screen.height) : screen.y;
    auto const screen_width = static_cast<float>(screen.width);
    auto const window_width = static_cast<float>(width);
    auto const scaled_texture_width = window_width * static_cast<float>(texture.width);
    auto const screen_height = static_cast<float>(screen.height);
    auto const scale_x = screen_width / scaled_texture_width;
    auto const window_height = static_cast<float>(height);
    auto const scaled_texture_height = window_height * static_cast<float>(texture.height);
    auto const offset_x = static_cast<float>(screen.x) / window_width - screen_width * static_cast<float>(texture.x) / scaled_texture_width;
    auto const offset_y =
        static_cast<float>(screen_y) / window_height - screen_height * static_cast<float>(texture.y) / scaled_texture_height;
    parameters.scale_and_offset = {.x = scale_x, .y = screen_height / scaled_texture_height, .z = offset_x, .w = offset_y};
    auto const texture_width = static_cast<double>(texture.width);
    auto const texture_height = static_cast<double>(texture.height);
    auto& half_size_and_center = parameters.half_size_and_center;
    half_size_and_center.x = static_cast<float>(texture_width * 0.5);
    half_size_and_center.y = static_cast<float>(texture_height * 0.5);
    half_size_and_center.z = static_cast<float>(texture_width * 0.5 + static_cast<double>(texture.x));
    half_size_and_center.w = static_cast<float>(texture_height * 0.5 + static_cast<double>(texture.y));
    if (flipped) {
        half_size_and_center.y = -half_size_and_center.y;
    }
}

void set_depth_range(bool enabled, float near, float far) {
    auto& range = DepthRange::instance();
    range.enabled = enabled;
    range.near = near;
    range.far = far;
    auto const length = far - near;
    range.length = length;
    range.product = near * far;
    if (!(std::fabs(far - near) >= SMALLEST_DIVISOR)) {
        range.inverse_length = 0;
        range.offset = 0;
        return;
    }
    range.inverse_length = 1.0f / length;
    range.offset = -near / length;
}

void set_packed_fade_parameters(std::uint16_t packed) {
    packed_fade_value = packed;
    auto& parameters = mutable_fade_uniform();
    if (packed == 0) {
        parameters.x = 1;
        parameters.y = 0;
        return;
    }
    constexpr auto BYTE_SCALE = 0.003921569f;
    auto const inverted_high = (~static_cast<std::uint32_t>(packed) >> 8) & 0xffu;
    parameters.x = static_cast<float>(inverted_high) * BYTE_SCALE;
    auto const low = static_cast<float>(static_cast<std::uint32_t>(packed) & 0xffu) * BYTE_SCALE;
    auto const offset_low = low + 0.0013020834f;
    parameters.y = inverted_high == 0xff ? offset_low : low;
}

float* program_environment_state(std::int32_t state, EnvironmentParameters const& parameters, GameObject const* object, std::int32_t* count) {
    auto& scratch = program_environment_scratch();
    auto& value = scratch.columns[0];
    switch (state) {
    case 1:
        return texture_projection_environment(count);
    case 2:
        wind_sway_environment(parameters_or_default<TreeWindParameters>(parameters), object, count);
        return scratch_data();
    case 3:
        value = {.x = 0, .y = 0, .z = 0, .w = 1};
        if (object != nullptr) {
            Vector3<float> translation;
            object->root_translation(translation);
            value.x = translation.x;
            value.y = translation.y;
            value.z = translation.z;
        }
        *count = 1;
        return scratch_data();
    case 4:
        if (object == nullptr) {
            set_identity_rows(scratch);
        } else {
            for (std::size_t row = 0; row < 3; ++row) {
                auto const& source = object->world.rows[row];
                scratch.columns[row] = {.x = source[0], .y = source[1], .z = source[2], .w = source[3]};
            }
        }
        *count = 3;
        return scratch_data();
    case 5:
        if (object == nullptr) {
            set_identity_rows(scratch);
            scratch.columns[3] = {.x = 0, .y = 0, .z = 0, .w = 1};
        } else {
            if (!object->inverse_world_ready()) {
                object->update_inverse_world();
            }
            Matrix4x4<float> inverse;
            convert_to_matrix4x4(object->inverse_world, inverse);
            scratch = inverse;
        }
        *count = 3;
        return scratch_data();
    case 6: {
        *count = 4;
        if (object == nullptr) {
            return const_cast<float*>(&SceneMatrixState::instance().previous_view_projection_transposed.columns[0].x);
        }
        auto const& world = frame_number() == object->world_frame ? object->previous_world : object->world;
        convert_to_matrix4x4(world, scratch);
        auto& second = program_environment_second_scratch();
        concatenate_matrix4x4_dispatched(previous_view_projection(), scratch, second);
        transpose_matrix4x4(second, scratch);
        return scratch_data();
    }
    case 7:
        *count = 2;
        billboard_axes_environment(object, std::span(scratch.columns).first<2>());
        return scratch_data();
    case 8:
        object_fade_environment(object, &value);
        *count = 1;
        return scratch_data();
    case 9:
        sun_color_environment(object, count);
        return scratch_data();
    case 10:
    case 11: {
        *count = 1;
        auto const factor = object == nullptr ? default_sky_light_factor() : object->sky_light_factor;
        auto const& color = sun_light_colors()[state == 10 ? 0 : 1];
        value.x = color.x * factor;
        value.y = color.y * factor;
        value.z = factor * color.z;
        value.w = 0;
        return scratch_data();
    }
    case 12:
        *count = 3;
        wind_bend_environment(parameters_or_default<PlantWindParameters>(parameters), object, std::span(scratch.columns).first<3>());
        return scratch_data();
    case 13:
        *count = 3;
        wind_wave_environment(parameters_or_default<PlantWindParameters>(parameters), object, std::span(scratch.columns).first<3>());
        return scratch_data();
    case 14:
        wind_object_environment(object, &value);
        *count = 1;
        return scratch_data();
    case 15:
        return custom_parameter_environment(parameters_or_default<EntityColorParameters>(parameters), object, count);
    case 16:
        return clamped_custom_parameter_environment(parameters_or_default<EntityColorParameters>(parameters), object, count);
    case 17:
        return linear_custom_parameter_environment(parameters_or_default<EntityColorParameters>(parameters), object, count);
    case 18: {
        EntityMessageGetObjectScale message{GameObjectMessageType::object_scale};
        if (object != nullptr && const_cast<GameObject*>(object)->handle_message(&message)) {
            value.x = message.scale.x;
            value.y = message.scale.y;
            value.z = message.scale.z;
        } else {
            value.x = 1;
            value.y = 1;
            value.z = 1;
        }
        value.w = 1;
        *count = 1;
        return scratch_data();
    }
    case 19:
        object_lod_fade_environment(object, &value);
        *count = 1;
        return scratch_data();
    case 20:
        object_lod_scale_environment(object, std::span(scratch.columns).first<2>());
        *count = 2;
        return scratch_data();
    case 21:
        return entity_parameters_environment(parameters_or_default<EntityParameterRange>(parameters), object, count);
    case 23:
        return view_projection_environment(count);
    case 24:
        *count = 1;
        return &light_environment_vectors()[1].x;
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
    case 34:
    case 35:
    case 36: {
        *count = 1;
        constexpr std::array<Vector4<float> RendererLight::*, 12> MEMBERS = {
            &RendererLight::position,       &RendererLight::color,          &RendererLight::spot_direction, &RendererLight::range_parameters,
            &RendererLight::color,          &RendererLight::position,       &RendererLight::spot_direction, &RendererLight::range_parameters,
            &RendererLight::color,          &RendererLight::position,       &RendererLight::spot_direction, &RendererLight::range_parameters,
        };
        auto const slot = static_cast<std::size_t>(state - 25);
        auto const& light = *current_lights()[slot / 4];
        return const_cast<float*>(&(light.*MEMBERS[slot]).x);
    }
    case 37:
        *count = 1;
        return constant_data(distance_fog_parameters());
    case 38:
        *count = 1;
        return constant_data(ground_fog_parameters());
    case 39:
        *count = 1;
        return constant_data(ground_fog_plane());
    case 40:
        *count = 1;
        return constant_data(ground_fog_plane_world());
    case 41:
        *count = 1;
        value.x = shader_time;
        value.y = previous_shader_time;
        value.z = 0;
        value.w = 0;
        return scratch_data();
    case 42:
        wave_environment(parameters_or_default<SineWaveParameters>(parameters), count);
        return scratch_data();
    case 43: {
        auto const rotation_parameters = parameters_or_default<RotationParameters>(parameters);
        auto const angle = (rotation_parameters.frequency * shader_time + rotation_parameters.phase) * FULL_TURN * 0.5f;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        Quaternion<float> const rotation{
            .x = rotation_parameters.axis.x * sine, .y = rotation_parameters.axis.y * sine, .z = rotation_parameters.axis.z * sine, .w = cosine};
        rotation.to_matrix4x4(scratch);
        transpose_matrix4x4(scratch, scratch);
        *count = 3;
        return scratch_data();
    }
    case 44: {
        auto const move = parameters_or_default<MoveParameters>(parameters);
        auto const wave = move.wave.evaluate(shader_time);
        value.x = move.direction.x * wave;
        value.y = move.direction.y * wave;
        value.z = wave * move.direction.z;
        value.w = 0;
        *count = 1;
        return scratch_data();
    }
    case 45:
        return model_view_environment(count);
    case 46:
        texture_rotation_about_center(std::span(scratch.columns).first<2>(), parameters_or_default<TextureRotationParameters>(parameters).speed, shader_time);
        *count = 2;
        return scratch_data();
    case 47: {
        auto const wave = parameters_or_default<WaveformParameters>(parameters).evaluate(shader_time);
        texture_scale_about_center(wave, value.x, value.y);
        value.z = 0;
        value.w = 0;
        *count = 1;
        return scratch_data();
    }
    case 48: {
        auto const& range = DepthRange::instance();
        value.x = range.enabled ? range.near : 0.0f;
        value.y = range.far;
        value.z = -range.length;
        value.w = range.product;
        *count = 1;
        return scratch_data();
    }
    case 49: {
        auto const& range = DepthRange::instance();
        value.x = range.near;
        value.y = range.far;
        auto const inverse_length = -1.0f / range.length;
        value.z = !(std::fabs(range.length) >= SMALLEST_DIVISOR) ? 0.0f : inverse_length;
        auto const inverse_product = 1.0f / range.product;
        value.w = !(range.product >= SMALLEST_DIVISOR) ? 0.0f : inverse_product;
        *count = 1;
        return scratch_data();
    }
    case 50: {
        *count = 1;
        auto const& range = DepthRange::instance();
        value.x = range.inverse_length;
        value.y = range.offset;
        value.z = range.length;
        value.w = range.near;
        return scratch_data();
    }
    case 51: {
        auto const wave = parameters_or_default<WaveformParameters>(parameters).evaluate(shader_time);
        auto const limited = std::fmin(wave, 1.0f);
        auto const level = wave > 0 ? limited : 0.0f;
        value = {.x = level, .y = level, .z = level, .w = level};
        *count = 1;
        return scratch_data();
    }
    case 52:
        sun_position_environment(count);
        return scratch_data();
    case 53:
        *count = 1;
        if (screen_texture_parameters_dirty) {
            update_screen_texture_parameters();
        }
        return &ScreenTextureParameters::instance().scale_and_offset.x;
    case 54:
        *count = 1;
        if (screen_texture_parameters_dirty) {
            update_screen_texture_parameters();
        }
        return &ScreenTextureParameters::instance().half_size_and_center.x;
    case 55:
        *count = 1;
        return &mutable_camera_offset().x;
    case 56:
        *count = 3;
        inverse_model_view_transposed_environment();
        return &SceneMatrixState::instance().matrices.inverse_model_view_transposed.columns[0].x;
    case 57:
        *count = 4;
        return &SceneMatrixState::instance().projection.columns[0].x;
    case 58:
        *count = 1;
        return constant_data(program_environment_parameters()[static_cast<std::uint32_t>(parameters_or_default<UserParameter>(parameters).index)]);
    case 59: {
        auto const range = parameters_or_default<UserParameterRange>(parameters);
        *count = range.count;
        return constant_data(program_environment_parameters()[static_cast<std::uint32_t>(range.first)]);
    }
    default:
        invalid_program_environment_state(state);
    }
}

void invalid_program_environment_state(std::int32_t state) {
    std::string text;
    format_text(text, "InternalError: getProgramEnvState, invalid state enum %d\n", state);
    Tools::intern_error(text.c_str());
}

std::int32_t frame_number() {
    return static_cast<std::int32_t>(rendered_frame_count());
}
}
