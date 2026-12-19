#include "engine/light.hpp"

#include "engine/engine_option.hpp"
#include "engine/graph_tools.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace engine {

namespace {

float clamp_to_maximum(float value, float maximum) {
    if (!(value > 0)) {
        return 0;
    }
    if (value < maximum) {
        return value;
    }
    return maximum;
}
}

std::unique_ptr<Light> make_default_light() {
    auto light = std::unique_ptr<Light>(new Light);
    light->diffuse_color = 0xffffffff;
    light->specular_color = 0xff1a1a1a;
    light->type = LightType::directional;
    light->directional = true;
    light->cone_angle = 180;
    light->cone_cosine = -1;
    light->direction = {.x = 0, .y = 0, .z = -1};
    light->color_scale = 1;
    return light;
}

void Light::set_directional(Vector3<float> const& light_direction) {
    position = {.x = light_direction.x, .y = light_direction.y, .z = light_direction.z, .w = 0};
    spot_exponent = 0;
    range = 0;
    cone_angle = 180;
    cone_cosine = -1;
    direction = {.x = 0, .y = 0, .z = -1};
    up = {};
    type = LightType::directional;
}

void Light::set_point(Vector3<float> const& light_position, float light_range) {
    position = {.x = light_position.x, .y = light_position.y, .z = light_position.z, .w = 1};
    range = light_range;
    spot_exponent = 0;
    cone_angle = 180;
    cone_cosine = -1;
    direction = {.x = 0, .y = 0, .z = -1};
    up = {};
    type = LightType::point;
}

void Light::set_spot(Vector3<float> const& light_position, float light_cone_angle, float exponent, float light_range,
                     Vector3<float> const& light_direction, Vector3<float> const& light_up) {
    position = {.x = light_position.x, .y = light_position.y, .z = light_position.z, .w = 1};
    range = light_range;
    cone_angle = clamp_to_maximum(light_cone_angle, 89);
    cone_cosine = std::cos(static_cast<float>(engine::radians(static_cast<double>(cone_angle))));
    spot_exponent = clamp_to_maximum(exponent, 128);
    direction = light_direction;
    up = light_up;
    type = LightType::spot;
}

void Light::set_specular_color(std::uint32_t color) {
    specular_color = color;
}

void Light::set_diffuse_color(std::uint32_t color) {
    diffuse_color = color;
}

namespace {
constexpr auto RANGE_CONSTANT = 0.06666667f;
}

void update_point_light_state(RendererLight& state, LightEntity const& light, float intensity) {
    auto const scale = light_intensity_scale();
    auto const squared_radius = light.radius * light.radius;
    auto const quadratic = 15.0f / squared_radius;
    auto const valid = state.state_bits;
    auto& attenuation = state.attenuation;
    if (!has_flag(valid, LightStateBit::attenuation)) {
        state.dirty_bits |= LightDirtyBit::constant_attenuation | LightDirtyBit::linear_attenuation;
        attenuation.x = 1;
        attenuation.y = 0;
        state.dirty_bits |= LightDirtyBit::quadratic_attenuation;
        attenuation.z = quadratic;
    } else {
        if (attenuation.x != 1) {
            state.dirty_bits |= LightDirtyBit::constant_attenuation;
            attenuation.x = 1;
        }
        if (attenuation.y != 0) {
            state.dirty_bits |= LightDirtyBit::linear_attenuation;
            attenuation.y = 0;
        }
        if (attenuation.z != quadratic) {
            state.dirty_bits |= LightDirtyBit::quadratic_attenuation;
            attenuation.z = quadratic;
        }
    }
    auto const scaled_intensity = scale * intensity;
    auto updated_valid = valid | LightStateBit::attenuation;
    state.state_bits = updated_valid;
    auto const inverse_squared_radius = 1.0f / squared_radius;
    auto& range = state.range_parameters;
    if (!has_flag(valid, LightStateBit::range) || range.x != RANGE_CONSTANT || range.y != inverse_squared_radius || range.z != quadratic) {
        state.dirty_bits |= LightDirtyBit::range;
        updated_valid = valid | LightStateBit::range | LightStateBit::attenuation;
        state.state_bits = updated_valid;
        range.x = RANGE_CONSTANT;
        range.y = inverse_squared_radius;
        range.z = quadratic;
    }
    auto const red = scaled_intensity * light.color.x;
    auto const green = scaled_intensity * light.color.y;
    auto const blue = scaled_intensity * light.color.z;
    auto const& color = state.color;
    if (!has_flag(updated_valid, LightStateBit::color) || red != color.x || green != color.y || blue != color.z || color.w != 0) {
        updated_valid |= LightStateBit::color;
        state.state_bits = updated_valid;
        state.dirty_bits |= LightDirtyBit::color;
        state.color = {.x = red, .y = green, .z = blue, .w = 0};
    }
    if (!has_flag(updated_valid, LightStateBit::enabled)) {
        state.dirty_bits |= LightDirtyBit::validated;
        state.state_bits = updated_valid | LightStateBit::enabled;
    }
}

namespace {
constexpr auto SMALLEST_CONE_DEGREES = 0.1f;
constexpr auto DIRECTION_EPSILON = 0x1p-22f;

Vector3<float> offset_vector(Vector3<float> const& base, float scale, Vector3<float> const& direction) {
    return {.x = offset_by(base.x, scale, direction.x), .y = offset_by(base.y, scale, direction.y), .z = offset_by(base.z, scale, direction.z)};
}

double sphere_volume(float radius) {
    return static_cast<double>(radius * (radius * radius)) * engine::radians(240.0);
}

void place_frustum_corners(Frustum& frustum, Vector3<float> const& near_base, float near_scale, Vector3<float> const& far_base, float far_scale,
                           std::array<Vector3<float>, 4> const& directions) {
    for (std::size_t index = 0; index < directions.size(); ++index) {
        frustum.corners[index] = offset_vector(near_base, near_scale, directions[index]);
        frustum.corners[index + directions.size()] = offset_vector(far_base, far_scale, directions[index]);
    }
}
}

void LightBoundingObject::use_eye_sphere_when_larger(double far_volume, Vector3<float> const& eye, float far_distance) {
    if (sphere_volume(radius) > far_volume) {
        center = eye;
        radius = far_distance;
    }
}

void LightEntity::update_spot_projection() {
    auto const requested_degrees = cone_angle_degrees;
    auto const limited_degrees = requested_degrees > SMALLEST_CONE_DEGREES ? std::fmin(requested_degrees, 87.0f) : SMALLEST_CONE_DEGREES;
    auto half_angle = static_cast<float>(engine::radians(static_cast<double>(limited_degrees)));
    auto tangent = std::tan(half_angle);
    auto const reach = volume_enabled ? volume_size : SMALLEST_CONE_DEGREES;
    auto aspect_scale = 0.0f;
    if (tangent >= std::numeric_limits<float>::min()) {
        auto const clamped_reach = std::max(reach, 0.0f);
        auto const half_reach = clamped_reach * 0.5f;
        aspect_scale = half_reach / tangent;
    }
    auto const unrestricted_tangent = tangent;
    if (cone >= DIRECTION_EPSILON) {
        auto const falloff = std::pow(0.00625f, 1.0f / cone);
        auto const clamped_falloff = falloff > 0 ? std::fmin(falloff, 1.0f) : 0.0f;
        auto const limit_angle = std::acos(clamped_falloff);
        if (limit_angle < half_angle) {
            half_angle = limit_angle;
            tangent = std::tan(limit_angle);
        }
    }
    auto const final_tangent = tangent;
    auto const final_half_angle = half_angle;
    auto const view_direction = size;
    Vector3<float> reference_axis;
    auto use_up = false;
    if (up.x != 0 || up.y != 0 || up.z != 0) {
        auto const partial = view_direction.y * up.y;
        auto const first_dot = up.x * view_direction.x + partial;
        auto const second_dot = up.z * view_direction.z + first_dot;
        use_up = static_cast<double>(std::fabs(second_dot)) < 0.9;
    }
    if (use_up) {
        reference_axis = up;
    } else {
        auto const absolute_x = std::fabs(view_direction.x);
        auto const absolute_y = std::fabs(view_direction.y);
        auto const largest_xy = absolute_y > absolute_x ? absolute_y : absolute_x;
        auto const absolute_z = std::fabs(view_direction.z);
        std::size_t axis_index = absolute_y > absolute_x ? 2 : 1;
        if (absolute_z > largest_xy) {
            axis_index = 0;
        }
        std::array<float, 3> components = {};
        components[axis_index] = 1.0f;
        reference_axis = {.x = components[0], .y = components[1], .z = components[2]};
    }
    auto const near_distance = std::fmax(aspect_scale, SMALLEST_CONE_DEGREES);
    auto const light_radius = radius;
    auto const origin = direction;
    auto const perpendicular = GraphTools::perpendicular_component(reference_axis, view_direction, true);
    auto const squared_y = perpendicular.y * perpendicular.y;
    auto const squared_xy = perpendicular.x * perpendicular.x + squared_y;
    auto const squared_length = perpendicular.z * perpendicular.z + squared_xy;
    auto const perpendicular_length = std::sqrt(squared_length);
    Vector3<float> side = {};
    if (!(perpendicular_length < DIRECTION_EPSILON)) {
        auto const inverse = 1.0f / perpendicular_length;
        side = {.x = perpendicular.x * inverse, .y = perpendicular.y * inverse, .z = perpendicular.z * inverse};
    }
    auto const far_distance = near_distance + light_radius;
    Vector3<float> upward;
    cross_generic(view_direction, side, upward);
    auto const squared_upward_y = upward.y * upward.y;
    auto const squared_upward_xy = upward.x * upward.x + squared_upward_y;
    auto const squared_upward_length = upward.z * upward.z + squared_upward_xy;
    auto const upward_length = std::sqrt(squared_upward_length);
    if (!(upward_length < DIRECTION_EPSILON)) {
        auto const inverse = 1.0f / upward_length;
        upward = {.x = upward.x * inverse, .y = upward.y * inverse, .z = upward.z * inverse};
    } else {
        upward = {};
    }
    Vector3<float> const eye = {
        .x = origin.x - near_distance * view_direction.x,
        .y = origin.y - near_distance * view_direction.y,
        .z = origin.z - near_distance * view_direction.z,
    };
    Vector3<float> const near_offset = {
        .x = near_distance * view_direction.x,
        .y = near_distance * view_direction.y,
        .z = near_distance * view_direction.z,
    };
    Vector3<float> const far_offset = {
        .x = view_direction.x * far_distance,
        .y = view_direction.y * far_distance,
        .z = view_direction.z * far_distance,
    };
    Vector3<float> const far_base = {.x = eye.x + far_offset.x, .y = eye.y + far_offset.y, .z = eye.z + far_offset.z};
    Vector3<float> const near_base = {.x = eye.x + near_offset.x, .y = eye.y + near_offset.y, .z = eye.z + near_offset.z};
    auto const side_original = side;
    Vector3<float> side_negated = {.x = -side.x, .y = -side.y, .z = -side.z};
    Vector3<float> side_scaled = side;
    if (cookie_clip_side_maximum > cookie_clip_side_minimum) {
        auto const first_scale = cookie_clip_side_minimum * -2.0f + 1.0f;
        side_scaled = {.x = side.x * first_scale, .y = side.y * first_scale, .z = side.z * first_scale};
        auto const second_scale = cookie_clip_side_maximum * 2.0f + -1.0f;
        side_negated = {.x = second_scale * side_negated.x, .y = second_scale * side_negated.y, .z = second_scale * side_negated.z};
    }
    auto const near_tangent_scale = unrestricted_tangent * near_distance;
    auto const far_tangent_scale = unrestricted_tangent * far_distance;
    Vector3<float> upward_negated = {.x = -upward.x, .y = -upward.y, .z = -upward.z};
    Vector3<float> upward_scaled = upward;
    if (cookie_clip_up_maximum > cookie_clip_up_minimum) {
        auto const first_scale = cookie_clip_up_minimum * -2.0f + 1.0f;
        upward_negated = {.x = first_scale * upward_negated.x, .y = first_scale * upward_negated.y, .z = first_scale * upward_negated.z};
        auto const second_scale = cookie_clip_up_maximum * 2.0f + -1.0f;
        upward_scaled = {.x = upward.x * second_scale, .y = upward.y * second_scale, .z = upward.z * second_scale};
    }
    auto const lower_left = side_negated + upward_negated;
    auto const lower_right = side_negated + upward_scaled;
    auto const upper_left = upward_negated + side_scaled;
    auto const upper_right = upward_scaled + side_scaled;
    std::array<Vector3<float>, 4> const directions = {lower_left, lower_right, upper_left, upper_right};
    place_frustum_corners(first_bounds.frustum, near_base, near_tangent_scale, far_base, far_tangent_scale, directions);
    first_bounds.frustum.compute_planes();
    first_bounds.has_frustum = true;
    first_bounds.fit_frustum_sphere();
    auto const far_volume = sphere_volume(far_distance);
    first_bounds.use_eye_sphere_when_larger(far_volume, eye, far_distance);
    bounding_object.center = first_bounds.center;
    bounding_object.radius = first_bounds.radius;
    bounding_object.frustum = first_bounds.frustum;
    bounding_object.is_unbounded = first_bounds.is_unbounded;
    auto const final_near_scale = near_distance * final_tangent;
    auto const final_far_scale = final_tangent * far_distance;
    place_frustum_corners(bounding_object.frustum, near_base, final_near_scale, far_base, final_far_scale, directions);
    bounding_object.frustum.compute_planes();
    bounding_object.has_frustum = true;
    bounding_object.fit_frustum_sphere();
    bounding_object.use_eye_sphere_when_larger(far_volume, eye, far_distance);
    if (!volume_enabled && !casts_shadows && cookie_texture == nullptr) {
        projector_dirty = true;
        return;
    }
    projection.set_perspective(final_half_angle + final_half_angle, 1.0f, near_distance, far_distance);
    view.set_look_at(eye.x, eye.y, eye.z, eye.x + size.x, eye.y + size.y, eye.z + size.z, side_original.x, side_original.y, side_original.z);
    if (volume_enabled) {
        auto const scale_limit = volume_range < radius ? volume_range : radius;
        auto const shadow_reach = std::max(scale_limit, SMALLEST_CONE_DEGREES);
        auto const shadow_distance = near_distance + shadow_reach;
        Vector3<float> const shadow_base = {
            .x = size.x * shadow_distance + eye.x,
            .y = size.y * shadow_distance + eye.y,
            .z = size.z * shadow_distance + eye.z,
        };
        auto const shadow_scale = unrestricted_tangent * shadow_distance;
        shadow_frustum = first_bounds.frustum;
        for (std::size_t index = 0; index < directions.size(); ++index) {
            shadow_frustum.corners[index + directions.size()] = offset_vector(shadow_base, shadow_scale, directions[index]);
        }
        shadow_frustum.compute_planes();
        shadow_center = eye;
    }
    projector_dirty = true;
}

float light_intensity_scale() {
    return 0.5f;
}
}
