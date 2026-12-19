#include "engine/quaternion.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace engine {
namespace {
template <typename Component>
Quaternion<Component> spherical_blend(Component fraction, Quaternion<Component> const& from, Quaternion<Component> const& to, Component cosine) {
    auto angle = std::acos(cosine);
    auto inverse_sine = 1 / std::sin(angle);
    auto to_weight = std::sin(angle * fraction) * inverse_sine;
    auto from_weight = std::sin((1 - fraction) * angle) * inverse_sine;
    return {
        .x = from.x * from_weight + to.x * to_weight,
        .y = from.y * from_weight + to.y * to_weight,
        .z = from.z * from_weight + to.z * to_weight,
        .w = from.w * from_weight + to.w * to_weight,
    };
}

template <typename Component>
Quaternion<Component> linear_blend(Component fraction, Quaternion<Component> const& from, Quaternion<Component> const& to) {
    auto from_weight = 1 - fraction;
    return {
        .x = from.x * from_weight + to.x * fraction,
        .y = from.y * from_weight + to.y * fraction,
        .z = from.z * from_weight + to.z * fraction,
        .w = from.w * from_weight + to.w * fraction,
    };
}

template <typename Component>
Component rotation_angle(Component w) {
    if (w >= 1) {
        return 0;
    }
    if (w <= -1) {
        return std::numbers::pi_v<Component> * 2;
    }
    return std::acos(w) * 2;
}
}

template <typename Component>
Quaternion<Component> Quaternion<Component>::product(Quaternion const& right) const {
    return {
        .x = w * right.x + x * right.w + y * right.z - z * right.y,
        .y = w * right.y - x * right.z + y * right.w + z * right.x,
        .z = w * right.z + x * right.y - y * right.x + z * right.w,
        .w = w * right.w - x * right.x - y * right.y - z * right.z,
    };
}

template <typename Component>
Quaternion<Component> Quaternion<Component>::log() const {
    if (std::fabs(w) < 1) {
        auto angle = std::acos(w);
        auto sine = std::sin(angle);
        if (std::fabs(sine) >= static_cast<Component>(smallest_divisor_magnitude)) {
            auto factor = angle / sine;
            return {.x = factor * x, .y = factor * y, .z = factor * z, .w = 0};
        }
    }
    return {.x = x, .y = y, .z = z, .w = 0};
}

template <typename Component>
Quaternion<Component> Quaternion<Component>::exp() const {
    auto angle = std::sqrt(x * x + y * y + z * z);
    Quaternion result = {.x = x, .y = y, .z = z};
    if (angle >= static_cast<Component>(smallest_divisor_magnitude)) {
        auto factor = std::sin(angle) / angle;
        result = {.x = x * factor, .y = y * factor, .z = z * factor};
    }
    result.w = std::cos(angle);
    return result;
}

template <typename Component>
void Quaternion<Component>::normalize() {
    auto squared_length = x * x + y * y + z * z + w * w;
    if (!(squared_length >= static_cast<Component>(SMALLEST_NORMALIZABLE_SQUARED_LENGTH))) {
        *this = {};
        return;
    }
    auto inverse_length = 1 / std::sqrt(squared_length);
    x = x * inverse_length;
    y = y * inverse_length;
    z = z * inverse_length;
    w = w * inverse_length;
}

template <typename Component>
void Quaternion<Component>::to_matrix(Matrix4x3rm<Component>& matrix) const {
    auto twice_xx = x * x * 2;
    auto twice_yy = y * y * 2;
    auto twice_zz = z * z * 2;
    auto twice_xz = x * z * 2;
    auto twice_yz = y * z * 2;
    auto twice_xy = x * y * 2;
    auto twice_zw = z * w * 2;
    auto twice_yw = y * w * 2;
    auto twice_xw = x * w * 2;
    matrix.rows = {{
        {1 - (twice_yy + twice_zz), twice_xy - twice_zw, twice_xz + twice_yw, 0},
        {twice_xy + twice_zw, 1 - (twice_xx + twice_zz), twice_yz - twice_xw, 0},
        {twice_xz - twice_yw, twice_yz + twice_xw, 1 - (twice_xx + twice_yy), 0},
    }};
}

template <typename Component>
void Quaternion<Component>::to_matrix4x4(Matrix4x4<Component>& matrix) const {
    auto twice_xx = x * x * 2;
    auto twice_yy = y * y * 2;
    auto twice_zz = z * z * 2;
    auto twice_xz = x * z * 2;
    auto twice_yz = y * z * 2;
    auto twice_xy = x * y * 2;
    auto twice_zw = z * w * 2;
    auto twice_yw = y * w * 2;
    auto twice_xw = x * w * 2;
    matrix.columns = {{
        {.x = 1 - (twice_yy + twice_zz), .y = twice_xy + twice_zw, .z = twice_xz - twice_yw, .w = 0},
        {.x = twice_xy - twice_zw, .y = 1 - (twice_xx + twice_zz), .z = twice_yz + twice_xw, .w = 0},
        {.x = twice_xz + twice_yw, .y = twice_yz - twice_xw, .z = 1 - (twice_xx + twice_yy), .w = 0},
        {.x = 0, .y = 0, .z = 0, .w = 1},
    }};
}

template <typename Component>
void Quaternion<Component>::to_matrix3x3(Matrix3x3<Component>& matrix) const {
    auto twice_xx = x * x * 2;
    auto twice_yy = y * y * 2;
    auto twice_zz = z * z * 2;
    auto twice_xz = x * z * 2;
    auto twice_yz = y * z * 2;
    auto twice_xy = x * y * 2;
    auto twice_zw = z * w * 2;
    auto twice_yw = y * w * 2;
    auto twice_xw = x * w * 2;
    matrix.columns = {{
        {.x = 1 - (twice_yy + twice_zz), .y = twice_xy + twice_zw, .z = twice_xz - twice_yw},
        {.x = twice_xy - twice_zw, .y = 1 - (twice_xx + twice_zz), .z = twice_yz + twice_xw},
        {.x = twice_xz + twice_yw, .y = twice_yz - twice_xw, .z = 1 - (twice_xx + twice_yy)},
    }};
}

template <typename Component>
void Quaternion<Component>::to_axis_angle(Vector3<Component>& axis, Component& angle) const {
    auto squared_length = x * x + y * y + z * z;
    if (!(squared_length >= static_cast<Component>(SMALLEST_NORMALIZABLE_SQUARED_LENGTH))) {
        angle = 0;
        axis = {.x = 1, .y = 0, .z = 0};
        return;
    }
    angle = rotation_angle(w);
    auto inverse_length = 1 / std::sqrt(squared_length);
    axis = {.x = inverse_length * x, .y = inverse_length * y, .z = inverse_length * z};
}

template <typename Component>
void Quaternion<Component>::set_from_matrix(Matrix4x3rm<Component> const& matrix) {
    auto const& rows = matrix.rows;
    auto trace_plus_one = rows[0][0] + rows[1][1] + rows[2][2] + 1;
    if (trace_plus_one >= 1) {
        auto scale = std::sqrt(trace_plus_one) * 2;
        w = scale * static_cast<Component>(0.25);
        x = (rows[2][1] - rows[1][2]) / scale;
        y = (rows[0][2] - rows[2][0]) / scale;
        z = (rows[1][0] - rows[0][1]) / scale;
        return;
    }
    constexpr std::array components = {&Quaternion::x, &Quaternion::y, &Quaternion::z};
    std::size_t largest = rows[0][0] > rows[1][1] ? 0 : 1;
    if (rows[2][2] > rows[largest][largest]) {
        largest = 2;
    }
    auto second = (largest + 1) % 3;
    auto third = (second + 1) % 3;
    auto scale = static_cast<Component>(std::sqrt(rows[largest][largest] - rows[second][second] - rows[third][third] + 1.0) * 2);
    this->*components[largest] = scale * static_cast<Component>(0.25);
    this->*components[second] = (rows[largest][second] + rows[second][largest]) / scale;
    this->*components[third] = (rows[largest][third] + rows[third][largest]) / scale;
    w = (rows[third][second] - rows[second][third]) / scale;
}

template <typename Component>
void Quaternion<Component>::set_from_matrix4x4(Matrix4x4<Component> const& matrix) {
    auto const& columns = matrix.columns;
    auto trace = columns[0].x + columns[1].y + columns[2].z + columns[3].w;
    if (trace >= 1) {
        auto scale = std::sqrt(trace) * 2;
        w = scale * static_cast<Component>(0.25);
        x = (columns[1].z - columns[2].y) / scale;
        y = (columns[2].x - columns[0].z) / scale;
        z = (columns[0].y - columns[1].x) / scale;
        return;
    }
    constexpr std::array components = {&Quaternion::x, &Quaternion::y, &Quaternion::z};
    constexpr std::array COLUMN_COMPONENTS = {&Vector4<Component>::x, &Vector4<Component>::y, &Vector4<Component>::z};
    auto element = [&](std::size_t column, std::size_t row) {
        return columns[column].*COLUMN_COMPONENTS[row];
    };
    std::size_t largest = element(0, 0) > element(1, 1) ? 0 : 1;
    if (element(2, 2) > element(largest, largest)) {
        largest = 2;
    }
    auto second = (largest + 1) % 3;
    auto third = (second + 1) % 3;
    auto scale = static_cast<Component>(std::sqrt(element(largest, largest) - element(second, second) - element(third, third) + 1.0) * 2);
    this->*components[largest] = scale * static_cast<Component>(0.25);
    this->*components[second] = (element(second, largest) + element(largest, second)) / scale;
    this->*components[third] = (element(third, largest) + element(largest, third)) / scale;
    w = (element(second, third) - element(third, second)) / scale;
}

template <typename Component>
void Quaternion<Component>::slerp(Component fraction, Quaternion const& from, Quaternion const& to) {
    auto cosine = dot(from, to);
    if (std::fabs(cosine) < 0.95) {
        *this = spherical_blend(fraction, from, to, cosine);
        return;
    }
    *this = linear_blend(fraction, from, to);
    normalize();
}

template <typename Component>
void Quaternion<Component>::slerp_shortest(Component fraction, Quaternion const& from, Quaternion const& to) {
    auto cosine = dot(from, to);
    auto target = to;
    if (cosine < 0) {
        cosine = -cosine;
        target = {.x = -to.x, .y = -to.y, .z = -to.z, .w = -to.w};
    }
    if (cosine < 0.95f) {
        *this = spherical_blend(fraction, from, target, cosine);
        return;
    }
    *this = linear_blend(fraction, from, target);
    normalize();
}

template <typename Component>
void Quaternion<Component>::squad(Component fraction, Quaternion const& from, Quaternion const& from_control, Quaternion const& to_control,
                                  Quaternion const& to) {
    auto blend_fraction = static_cast<Component>(2.0 * fraction * (1.0 - fraction));
    Quaternion outer;
    outer.slerp(fraction, from, to);
    Quaternion inner;
    inner.slerp(fraction, from_control, to_control);
    slerp(blend_fraction, outer, inner);
}

template <typename Component>
void Quaternion<Component>::set_squad_control_point(Quaternion const& previous, Quaternion const& current, Quaternion const& next) {
    Quaternion const conjugate = {.x = -current.x, .y = -current.y, .z = -current.z, .w = current.w};
    auto const toward_previous = conjugate.product(previous).log();
    auto const toward_next = conjugate.product(next).log();
    Quaternion const tangent = {
        .x = (toward_previous.x + toward_next.x) * static_cast<Component>(-0.25),
        .y = (toward_previous.y + toward_next.y) * static_cast<Component>(-0.25),
        .z = (toward_previous.z + toward_next.z) * static_cast<Component>(-0.25),
        .w = (toward_previous.w + toward_next.w) * static_cast<Component>(-0.25),
    };
    *this = current.product(tangent.exp());
}

template Quaternion<float> Quaternion<float>::product(Quaternion const& right) const;
template Quaternion<double> Quaternion<double>::product(Quaternion const& right) const;
template Quaternion<float> Quaternion<float>::log() const;
template Quaternion<float> Quaternion<float>::exp() const;
template void Quaternion<float>::normalize();
template void Quaternion<double>::normalize();
template void Quaternion<float>::to_matrix(Matrix4x3rm<float>& matrix) const;
template void Quaternion<double>::to_matrix(Matrix4x3rm<double>& matrix) const;
template void Quaternion<float>::to_matrix4x4(Matrix4x4<float>& matrix) const;
template void Quaternion<float>::to_matrix3x3(Matrix3x3<float>& matrix) const;
template void Quaternion<double>::to_matrix4x4(Matrix4x4<double>& matrix) const;
template void Quaternion<float>::to_axis_angle(Vector3<float>& axis, float& angle) const;
template void Quaternion<float>::set_from_matrix(Matrix4x3rm<float> const& matrix);
template void Quaternion<double>::set_from_matrix(Matrix4x3rm<double> const& matrix);
template void Quaternion<float>::set_from_matrix4x4(Matrix4x4<float> const& matrix);
template void Quaternion<double>::set_from_matrix4x4(Matrix4x4<double> const& matrix);
template void Quaternion<float>::slerp(float fraction, Quaternion const& from, Quaternion const& to);
template void Quaternion<double>::slerp(double fraction, Quaternion const& from, Quaternion const& to);
template void Quaternion<float>::slerp_shortest(float fraction, Quaternion const& from, Quaternion const& to);
template void Quaternion<double>::slerp_shortest(double fraction, Quaternion const& from, Quaternion const& to);
template void Quaternion<float>::squad(float fraction, Quaternion const& from, Quaternion const& from_control, Quaternion const& to_control,
                                       Quaternion const& to);
template void Quaternion<double>::squad(double fraction, Quaternion const& from, Quaternion const& from_control,
                                        Quaternion const& to_control, Quaternion const& to);
template void Quaternion<double>::set_squad_control_point(Quaternion const& previous, Quaternion const& current, Quaternion const& next);
}
