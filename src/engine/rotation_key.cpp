#include "engine/rotation_key.hpp"

#include "engine/matrix.hpp"

#include <cmath>
#include <cstddef>

namespace engine {
namespace {
constexpr Vector3<float> AXIS_X = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
constexpr Vector3<float> AXIS_Y = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
constexpr Vector3<float> AXIS_Z = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
}

void RotationKey::set_rotation_from_axes(float about_x, float about_y, float about_z) {
    if (about_x != 0.0f && about_y == 0.0f && about_z == 0.0f) {
        set(about_x, AXIS_X);
        return;
    }
    if (about_x == 0.0f && about_y != 0.0f && about_z == 0.0f) {
        set(about_y, AXIS_Y);
        return;
    }
    if (about_x == 0.0f && about_y == 0.0f && about_z != 0.0f) {
        set(about_z, AXIS_Z);
        return;
    }
    auto matrix = Matrix4x3rm<float>::identity();
    matrix.rotate_locally_around_y(about_y);
    matrix.rotate_locally_around_x(about_x);
    matrix.rotate_locally_around_z(about_z);
    Quaternion<float> combined;
    combined.set_from_matrix(matrix);
    set_from_rotation(combined);
}

void RotationKey::set_rotation_from_axis_and_angle(float key_angle) {
    auto const half_angle = key_angle * 0.5f;
    auto const sine = std::sin(half_angle);
    auto const cosine = std::cos(half_angle);
    rotation.w = cosine;
    rotation.x = axis.x * sine;
    rotation.y = axis.y * sine;
    rotation.z = sine * axis.z;
}

void RotationKey::set(float key_angle, Vector3<float> const& key_axis) {
    angle = key_angle;
    axis = key_axis;
    set_rotation_from_axis_and_angle(key_angle);
}

void RotationKey::set_from_rotation(Quaternion<float> const& key_rotation) {
    key_rotation.to_axis_angle(axis, angle);
    rotation = key_rotation;
}

void RotationKey::set_angle(float key_angle) {
    angle = key_angle;
    set_rotation_from_axis_and_angle(key_angle);
}
}
