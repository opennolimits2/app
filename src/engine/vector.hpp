#pragma once

#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>

namespace engine {

template <typename Component>
struct Vector2 {
    Component x = 0;
    Component y = 0;
};

template <typename Component>
struct Vector3 {
    Component x = 0;
    Component y = 0;
    Component z = 0;

    bool operator==(Vector3 const&) const = default;

    void normalize_unless_unit() {
        auto const squared = z * z + (x * x + y * y);
        if (std::abs(squared - 1) <= Component(2.0e-6)) {
            return;
        }
        *this = normalized(*this);
    }

    void expand_quarter_length() {
        auto const vector_length = std::sqrt(z * z + (x * x + y * y));
        if (std::abs(vector_length + Component(-0.25)) < Component(0x1p-14)) {
            x = x * 4;
            y = y * 4;
            z = z * 4;
        }
    }
};

template <typename Component>
struct Vector4 {
    Component x = 0;
    Component y = 0;
    Component z = 0;
    Component w = 0;

    bool operator==(Vector4 const&) const = default;
};

inline Vector3<double> radians(Vector3<double> const& degrees) {
    return {.x = radians(degrees.x), .y = radians(degrees.y), .z = radians(degrees.z)};
}

inline Vector3<double> degrees(Vector3<double> const& radians) {
    return {.x = degrees(radians.x), .y = degrees(radians.y), .z = degrees(radians.z)};
}

template <typename Component>
Vector3<Component> operator+(Vector3<Component> const& left, Vector3<Component> const& right) {
    return {.x = left.x + right.x, .y = left.y + right.y, .z = left.z + right.z};
}

template <typename Component>
Vector3<Component> operator-(Vector3<Component> const& left, Vector3<Component> const& right) {
    return {.x = left.x - right.x, .y = left.y - right.y, .z = left.z - right.z};
}

template <typename Component>
Vector3<Component> operator*(Vector3<Component> const& vector, Component factor) {
    return {.x = vector.x * factor, .y = vector.y * factor, .z = vector.z * factor};
}

template <typename Component>
Component horizontal_length(Vector3<Component> const& vector) {
    auto const squared_x = vector.x * vector.x;
    auto const squared_z = vector.z * vector.z;
    return std::sqrt(squared_x + squared_z);
}

template <typename Component>
Vector3<Component> componentwise_product(Vector3<Component> const& left, Vector3<Component> const& right) {
    return {.x = left.x * right.x, .y = left.y * right.y, .z = left.z * right.z};
}

template <typename Component>
Vector3<Component> xyz(Vector4<Component> const& vector) {
    return {.x = vector.x, .y = vector.y, .z = vector.z};
}

template <typename Component>
std::array<Component, 3> component_array(Vector3<Component> const& vector) {
    return {vector.x, vector.y, vector.z};
}

template <typename Component>
Vector3<Component> componentwise_absolute(Vector3<Component> const& vector) {
    return {.x = std::fabs(vector.x), .y = std::fabs(vector.y), .z = std::fabs(vector.z)};
}

template <typename Component>
Vector3<Component> interpolated(Vector3<Component> const& first, Vector3<Component> const& second, Component amount) {
    return {
        .x = first.x + amount * (second.x - first.x),
        .y = first.y + amount * (second.y - first.y),
        .z = first.z + amount * (second.z - first.z),
    };
}

template <typename Component>
void add_scaled(Vector3<Component>& target, Vector3<Component> const& value, Component factor) {
    target.x += value.x * factor;
    target.y += value.y * factor;
    target.z += value.z * factor;
}

template <typename Component>
Vector3<Component> operator/(Vector3<Component> const& vector, Component divisor) {
    return {.x = vector.x / divisor, .y = vector.y / divisor, .z = vector.z / divisor};
}

template <typename Component>
Vector4<Component> operator+(Vector4<Component> const& left, Vector4<Component> const& right) {
    return {.x = left.x + right.x, .y = left.y + right.y, .z = left.z + right.z, .w = left.w + right.w};
}

template <typename Component>
Vector4<Component> operator*(Vector4<Component> const& vector, Component factor) {
    return {.x = vector.x * factor, .y = vector.y * factor, .z = vector.z * factor, .w = vector.w * factor};
}

template <typename Component>
Component dot(Vector3<Component> const& left, Vector3<Component> const& right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

template <typename Component>
Component squared_length(Vector3<Component> const& vector) {
    return vector.z * vector.z + (vector.x * vector.x + vector.y * vector.y);
}

template <typename Component>
Component length(Vector3<Component> const& vector) {
    return std::sqrt(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z);
}

template <typename Component>
Vector3<Component> normalized(Vector3<Component> const& vector) {
    auto vector_length = length(vector);
    if (vector_length < negligible_magnitude<Component>) {
        return {};
    }
    return vector * (1 / vector_length);
}

template <typename Component>
Vector3<Component> fused_cross(Vector3<Component> const& left, Vector3<Component> const& right) {
    return {
        .x = left.y * right.z + right.y * -left.z,
        .y = left.z * right.x + right.z * -left.x,
        .z = left.x * right.y + right.x * -left.y,
    };
}

inline Vector3<float> narrowed(Vector3<double> const& vector) {
    return {.x = static_cast<float>(vector.x), .y = static_cast<float>(vector.y), .z = static_cast<float>(vector.z)};
}

inline bool same_vector(Vector3<float> const& left, Vector3<float> const& right) {
    return left.x == right.x && left.y == right.y && left.z == right.z;
}

inline float squared_distance(Vector3<float> const& first, Vector3<float> const& second) {
    auto const delta_x = first.x - second.x;
    auto const delta_y = first.y - second.y;
    auto const delta_z = first.z - second.z;
    return delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
}

inline float distance(Vector3<float> const& first, Vector3<float> const& second) {
    return std::sqrt(squared_distance(first, second));
}

inline Vector3<float> negated(Vector3<float> const& vector) {
    return {.x = -vector.x, .y = -vector.y, .z = -vector.z};
}

inline Vector3<float> raised(Vector3<float> const& position, float height) {
    auto result = position;
    result.y = result.y + height;
    return result;
}

inline float fused_dot(Vector3<float> const& left, Vector3<float> const& right) {
    return left.z * right.z + (left.x * right.x + left.y * right.y);
}
}
