#pragma once

#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace engine {

template <typename Component>
std::array<Component, 16> column_major_values(Matrix4x4<Component> const& matrix) {
    std::array<Component, 16> values;
    for (std::size_t column = 0; column != 4; ++column) {
        auto const& vector = matrix.columns[column];
        values[4 * column] = vector.x;
        values[4 * column + 1] = vector.y;
        values[4 * column + 2] = vector.z;
        values[4 * column + 3] = vector.w;
    }
    return values;
}

template <typename Component>
Matrix4x4<Component> matrix4x4_from_column_major(Component const* values) {
    Matrix4x4<Component> matrix;
    for (std::size_t column = 0; column != 4; ++column) {
        matrix.columns[column] = {.x = values[4 * column], .y = values[4 * column + 1], .z = values[4 * column + 2], .w = values[4 * column + 3]};
    }
    return matrix;
}

template <typename To, typename From>
void convert(Matrix4x3rm<From> const& from, Matrix4x3rm<To>& to);

template <typename To, typename From>
void convert_matrix4x4(Matrix4x4<From> const& from, Matrix4x4<To>& to);

template <typename To, typename From>
void convert_to_matrix4x4(Matrix4x3rm<From> const& from, Matrix4x4<To>& to);

void convert_to_matrix4x3rm(Matrix4x4<float> const& from, Matrix4x3rm<float>& to);

template <typename Component>
bool invert_matrix4x4(Matrix4x4<Component> const& matrix, Matrix4x4<Component>& inverse);

void multiply_affine_matrix4x4(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);

void transform_point_matrix4x3rm(Matrix4x3rm<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

void transform_point_matrix4x3rm_dispatched(Matrix4x3rm<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

inline Vector3<float> transformed_point(Matrix4x3rm<float> const& matrix, Vector3<float> const& point) {
    Vector3<float> result;
    transform_point_matrix4x3rm_dispatched(matrix, point, result);
    return result;
}

void transform_point_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

inline Vector3<float> transformed_point(Matrix4x4<float> const& matrix, Vector3<float> const& point) {
    Vector3<float> result;
    transform_point_matrix4x4_dispatched(matrix, point, result);
    return result;
}

void transform_point_matrix4x4(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

void rotate_vector_matrix4x4(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result);

void multiply_matrix4x4(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);

void multiply_matrix4x4_generic(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);

void multiply_affine_matrix4x4_generic(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);

void transform_point_matrix4x4_generic(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

void rotate_vector_matrix4x4_generic(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result);

void multiply_double_matrix4x4(Matrix4x4<double> const& left, Matrix4x4<double> const& right, Matrix4x4<double>& result);

void look_along(Matrix4x4<double>& view, Vector3<double> const& eye, Vector3<double> const& direction, Vector3<double> const& up);

void cross(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result);

void cross_generic(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result);

using Matrix4x4Product = void (*)(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);
using Vector3Transform = void (*)(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result);
using Vector3Product = void (*)(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result);

inline Matrix4x4Product multiply_matrix4x4_implementation = &multiply_matrix4x4_generic;
inline Matrix4x4Product concatenate_matrix4x4_implementation = &multiply_matrix4x4_generic;
inline Matrix4x4Product multiply_affine_matrix4x4_implementation = &multiply_affine_matrix4x4_generic;
inline Vector3Transform transform_point_matrix4x4_implementation = &transform_point_matrix4x4_generic;
inline Vector3Transform rotate_vector_matrix4x4_implementation = &rotate_vector_matrix4x4_generic;
inline Vector3Product cross_implementation = &cross_generic;

inline Vector4<float> transformed_homogeneous_point(Matrix4x4<float> const& matrix, Vector3<float> const& point) {
    auto const x_term = matrix.columns[0] * point.x;
    auto const y_term = matrix.columns[1] * point.y;
    auto const lateral = x_term + y_term;
    auto const z_term = matrix.columns[2] * point.z;
    auto const spatial = lateral + z_term;
    return matrix.columns[3] + spatial;
}

void multiply_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);
void concatenate_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);
void multiply_affine_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result);
void rotate_vector_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result);
void transpose_matrix4x4(Matrix4x4<float> const& source, Matrix4x4<float>& destination);

bool invert_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Matrix4x4<float>& inverse);

void cross_dispatched(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result);

inline Vector3<float> normalized_cross(Vector3<float> const& left, Vector3<float> const& right) {
    Vector3<float> product;
    cross_dispatched(left, right, product);
    return normalized(product);
}

void perpendicular(Vector3<float> const& vector, bool normalized, Vector3<float>& result);

void triangle_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float>& normal);

bool triangle_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float>& unit_normal,
                     Vector3<float>& normal);

void quad_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float> const& fourth,
                 Vector3<float>& normal);

void solve_matrix3x3(Matrix3x3<float> const& matrix, Vector3<float> const& vector, Vector3<float>& solution);

inline Vector3<float> normalized_rotation(Matrix4x3rm<float> const& transform, Vector3<float> const& vector) {
    return normalized(transform.rotate_vector(vector));
}

inline Vector3<float> negated_depth_axis(Matrix4x3rm<float> const& matrix) {
    return {.x = -matrix.rows[0][2], .y = -matrix.rows[1][2], .z = -matrix.rows[2][2]};
}

inline Vector3<float> to_translation(Matrix4x3rm<float> const& frame) {
    return {.x = frame.rows[0][3], .y = frame.rows[1][3], .z = frame.rows[2][3]};
}

inline Vector3<double> to_translation(Matrix4x3rm<double> const& frame) {
    return {.x = frame.rows[0][3], .y = frame.rows[1][3], .z = frame.rows[2][3]};
}

inline Vector3<float> column_at(Matrix4x3rm<float> const& frame, std::size_t column) {
    return {.x = frame.rows[0][column], .y = frame.rows[1][column], .z = frame.rows[2][column]};
}

inline Vector3<float> translated(Vector3<float> const& point, Vector3<double> const& offset) {
    return {.x = static_cast<float>(offset.x + static_cast<double>(point.x)),
            .y = static_cast<float>(offset.y + static_cast<double>(point.y)),
            .z = static_cast<float>(offset.z + static_cast<double>(point.z))};
}

inline float elevation_angle(Vector3<float> const& from, Vector3<float> const& to) {
    auto const rise = to.y - from.y;
    auto const run_x = to.x - from.x;
    auto const squared_x = run_x * run_x;
    auto const run_z = to.z - from.z;
    auto const squared_z = run_z * run_z;
    auto const run = std::sqrt(squared_x + squared_z);
    return std::atan2(rise, run);
}

inline float normalize(Vector3<float>& vector) {
    auto const vector_length = length(vector);
    if (vector_length < 0x1p-22f) {
        vector = {};
        return 0;
    }
    vector = vector * (1.0f / vector_length);
    return vector_length;
}
}
