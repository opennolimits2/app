#pragma once

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/vector.hpp"

namespace engine {

constexpr double SMALLEST_NORMALIZABLE_SQUARED_LENGTH = 0x1p-126;
constexpr double smallest_divisor_magnitude = 0x1p-22;

template <typename Component>
struct Quaternion {
    Component x = 0;
    Component y = 0;
    Component z = 0;
    Component w = 0;

    Quaternion product(Quaternion const& right) const;
    Quaternion conjugate() const {
        return {.x = -x, .y = -y, .z = -z, .w = w};
    }
    Quaternion operator*(Component factor) const {
        return {.x = x * factor, .y = y * factor, .z = z * factor, .w = w * factor};
    }
    Quaternion operator+(Quaternion const& right) const {
        return {.x = x + right.x, .y = y + right.y, .z = z + right.z, .w = w + right.w};
    }
    Quaternion operator-(Quaternion const& right) const {
        return {.x = x - right.x, .y = y - right.y, .z = z - right.z, .w = w - right.w};
    }
    Quaternion log() const;
    Quaternion exp() const;
    void normalize();
    void to_matrix(Matrix4x3rm<Component>& matrix) const;
    void to_matrix4x4(Matrix4x4<Component>& matrix) const;
    void to_matrix3x3(Matrix3x3<Component>& matrix) const;
    void to_axis_angle(Vector3<Component>& axis, Component& angle) const;
    void set_from_matrix(Matrix4x3rm<Component> const& matrix);
    void set_from_matrix4x4(Matrix4x4<Component> const& matrix);
    void slerp(Component fraction, Quaternion const& from, Quaternion const& to);
    void slerp_shortest(Component fraction, Quaternion const& from, Quaternion const& to);
    void squad(Component fraction, Quaternion const& from, Quaternion const& from_control, Quaternion const& to_control, Quaternion const& to);
    void set_squad_control_point(Quaternion const& previous, Quaternion const& current, Quaternion const& next);
};

template <typename Component>
Component dot(Quaternion<Component> const& left, Quaternion<Component> const& right) {
    return left.x * right.x + left.y * right.y + left.z * right.z + left.w * right.w;
}

}
