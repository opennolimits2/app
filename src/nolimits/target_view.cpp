#include "nolimits/target_view.hpp"

#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_layer_impl.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/user_interface.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto SMALLEST_TARGET_DISTANCE = 0x1p-22f;

constexpr auto DEFAULT_TARGET_FIELD_OF_VIEW = 65.0f;
}

void TargetView::update_matrix() {
    auto direction = target - eye;
    auto distance = length(direction);
    target_view_distance = distance < SMALLEST_TARGET_DISTANCE ? 0.0f : distance;
    target_view_distance_valid = true;
    if (!(distance >= SMALLEST_TARGET_DISTANCE)) {
        matrix = engine::Matrix4x3rm<float>::from_translation(eye);
        zoom_factor = 1;
        field_of_view_radians = engine::radians(DEFAULT_TARGET_FIELD_OF_VIEW);
        return;
    }
    auto inverse = 1 / distance;
    auto normalized_z = direction.z * inverse;
    auto normalized_y = direction.y * inverse;
    auto normalized_x = direction.x * inverse;
    auto heading = std::atan2(-(direction.x * inverse), -(direction.z * inverse));
    auto squared_x = normalized_x * normalized_x;
    auto squared_z = normalized_z * normalized_z;
    auto elevation = std::atan2(normalized_y, std::sqrt(squared_x + squared_z));
    matrix = engine::Matrix4x3rm<float>::from_translation(eye);
    matrix.rotate_locally_around_y(heading);
    matrix.rotate_locally_around_x(elevation);
    auto field_of_view_degrees = DEFAULT_TARGET_FIELD_OF_VIEW;
    if (distance > 1) {
        field_of_view_degrees = DEFAULT_TARGET_FIELD_OF_VIEW / ((distance + -1.0f) * 0.05f + 1);
        if (field_of_view_degrees < 1) {
            field_of_view_degrees = 1;
        }
    }
    auto zoom_root = static_cast<float>(std::tan(engine::radians(static_cast<double>(field_of_view_degrees) * 0.5)) /
                                        0x1.462e12bed8416p-1);
    zoom_factor = zoom_root * zoom_root;
    field_of_view_radians = engine::radians(field_of_view_degrees);
}

void TargetView::camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    camera_matrix = matrix;
    valid = true;
    camera_position = eye;
}

void TargetView::update(float time_step, std::int32_t, std::int32_t, bool) {
    auto input = view_movement_input();
    if (input == engine::Vector3<float>{}) {
        return;
    }
    if (fast_view_movement) {
        input = input * 2.0f;
    } else if (slow_view_movement) {
        input = input * 0.5f;
    }
    auto direction = target - eye;
    auto distance = length(direction);
    engine::Vector3<float> unit;
    if (!(distance < SMALLEST_TARGET_DISTANCE)) {
        auto inverse = 1 / distance;
        unit = {.x = direction.x * inverse, .y = direction.y * inverse, .z = direction.z * inverse};
    }
    auto heading = std::atan2(-unit.x, -unit.z);
    auto squared_x = unit.x * unit.x;
    auto squared_z = unit.z * unit.z;
    auto elevation = std::atan2(unit.y, std::sqrt(squared_x + squared_z));
    auto rotation = engine::Matrix4x3rm<float>::identity();
    rotation.rotate_locally_around_y(heading);
    rotation.rotate_locally_around_x(elevation);
    auto rotated = rotation.rotate_vector(input);
    eye = rotated * time_step * 20.0f + eye;
    clamp_to_view_bounds(eye);
}

float TargetView::zoom() const {
    return zoom_factor;
}

float TargetView::field_of_view() const {
    return field_of_view_radians;
}

void TargetView::set_target(engine::Vector3<float> const& new_target) {
    target = new_target;
    update_matrix();
}

TargetView::TargetView() {
    has_zoom = true;
    eye = {};
    target = {};
    matrix = engine::Matrix4x3rm<float>::identity();
    field_of_view_radians = engine::radians(65.0f);
    zoom_factor = 1.0f;
}
}
