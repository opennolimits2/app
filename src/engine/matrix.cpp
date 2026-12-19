#include "engine/matrix.hpp"

#include "engine/matrix4x4.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace engine {
template <typename Real>
Matrix4x3rm<Real> Matrix4x3rm<Real>::identity() {
    return {.rows = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}};
}

template <typename Real>
void Matrix4x3rm<Real>::set_rotation_around_x(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    rows = {{{1, 0, 0, 0}, {0, cosine, -sine, 0}, {0, sine, cosine, 0}}};
}

template <typename Real>
void Matrix4x3rm<Real>::set_rotation_around_y(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    rows = {{{cosine, 0, sine, 0}, {0, 1, 0, 0}, {-sine, 0, cosine, 0}}};
}

template <typename Real>
void Matrix4x3rm<Real>::set_rotation_around_z(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    rows = {{{cosine, -sine, 0, 0}, {sine, cosine, 0, 0}, {0, 0, 1, 0}}};
}

template <typename Real>
void Matrix4x3rm<Real>::set_look_at(Real eye_x, Real eye_y, Real eye_z, Real target_x, Real target_y, Real target_z, Real up_x, Real up_y,
                                    Real up_z) {
    Matrix4x4<Real> view;
    view.set_look_at(eye_x, eye_y, eye_z, target_x, target_y, target_z, up_x, up_y, up_z);
    auto const& columns = view.columns;
    rows = {{
        {columns[0].x, columns[1].x, columns[2].x, columns[3].x},
        {columns[0].y, columns[1].y, columns[2].y, columns[3].y},
        {columns[0].z, columns[1].z, columns[2].z, columns[3].z},
    }};
}

template <typename Real>
bool Matrix4x3rm<Real>::is_identity() const {
    auto const unit = identity();
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 4; ++column) {
            if (rows[row][column] != unit.rows[row][column]) {
                return false;
            }
        }
    }
    return true;
}

template <typename Real>
bool Matrix4x3rm<Real>::invert_affine_into(Matrix4x3rm& inverse) const {
    auto positive = Real(0);
    auto negative = Real(0);
    auto accumulate = [&](Real term) {
        if (term >= 0) {
            positive += term;
        } else {
            negative += term;
        }
    };
    accumulate(rows[0][0] * rows[1][1] * rows[2][2]);
    accumulate(rows[1][0] * rows[2][1] * rows[0][2]);
    accumulate(rows[2][0] * rows[0][1] * rows[1][2]);
    accumulate(-rows[2][0] * rows[1][1] * rows[0][2]);
    accumulate(-rows[1][0] * rows[0][1] * rows[2][2]);
    accumulate(-rows[0][0] * rows[2][1] * rows[1][2]);
    auto determinant = positive + negative;
    if (determinant == 0) {
        return false;
    }
    if (std::abs(determinant / (positive - negative)) < Real(0x1p-22)) {
        return false;
    }
    auto inverse_determinant = 1 / determinant;
    inverse.rows[0][0] = (rows[1][1] * rows[2][2] - rows[2][1] * rows[1][2]) * inverse_determinant;
    inverse.rows[0][1] = (-rows[0][1] * rows[2][2] - rows[0][2] * -rows[2][1]) * inverse_determinant;
    inverse.rows[0][2] = (rows[0][1] * rows[1][2] - rows[1][1] * rows[0][2]) * inverse_determinant;
    inverse.rows[1][0] = (-rows[1][0] * rows[2][2] - rows[1][2] * -rows[2][0]) * inverse_determinant;
    inverse.rows[1][1] = (rows[0][0] * rows[2][2] - rows[2][0] * rows[0][2]) * inverse_determinant;
    inverse.rows[1][2] = (-rows[0][0] * rows[1][2] - rows[0][2] * -rows[1][0]) * inverse_determinant;
    inverse.rows[2][0] = (rows[1][0] * rows[2][1] - rows[2][0] * rows[1][1]) * inverse_determinant;
    inverse.rows[2][1] = (-rows[0][0] * rows[2][1] - rows[0][1] * -rows[2][0]) * inverse_determinant;
    inverse.rows[2][2] = (rows[0][0] * rows[1][1] - rows[1][0] * rows[0][1]) * inverse_determinant;
    for (auto& inverse_row : inverse.rows) {
        inverse_row[3] = -rows[2][3] * inverse_row[2] - (rows[0][3] * inverse_row[0] + inverse_row[1] * rows[1][3]);
    }
    return true;
}

template <typename Real>
bool Matrix4x3rm<Real>::invert_similarity_into(Matrix4x3rm& inverse) const {
    auto squared_scale = rows[0][0] * rows[0][0] + rows[0][1] * rows[0][1] + rows[0][2] * rows[0][2];
    if (std::abs(squared_scale) < negligible_magnitude<Real>) {
        return false;
    }
    auto inverse_squared_scale = 1 / squared_scale;
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 3; ++column) {
            inverse.rows[column][row] = inverse_squared_scale * rows[row][column];
        }
    }
    for (auto& inverse_row : inverse.rows) {
        inverse_row[3] = -(inverse_row[0] * rows[0][3] + inverse_row[1] * rows[1][3] + inverse_row[2] * rows[2][3]);
    }
    return true;
}

template <typename Real>
void Matrix4x3rm<Real>::invert_rigid() {
    auto const source = rows;
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 3; ++column) {
            rows[row][column] = source[column][row];
        }
        rows[row][3] = -source[0][row] * source[0][3] + -source[1][row] * source[1][3] + -source[2][row] * source[2][3];
    }
}

template <typename Real>
void Matrix4x3rm<Real>::translate_locally(Real x, Real y, Real z) {
    for (auto& row : rows) {
        row[3] += row[0] * x + row[1] * y + row[2] * z;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::translate_locally_xy(Real x, Real y) {
    for (auto& row : rows) {
        row[3] += row[0] * x + row[1] * y;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::scale_globally(Real x, Real y, Real z) {
    for (auto& value : rows[0]) {
        value *= x;
    }
    for (auto& value : rows[1]) {
        value *= y;
    }
    for (auto& value : rows[2]) {
        value *= z;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_locally_around_x(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto& row : rows) {
        auto along_y = row[1];
        auto along_z = row[2];
        row[1] = along_y * cosine + along_z * sine;
        row[2] = along_z * cosine + -along_y * sine;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_globally_around_x(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    auto negated_sine = -sine;
    for (auto column = 0; column < 4; ++column) {
        auto along_y = rows[1][column];
        auto along_z = rows[2][column];
        rows[1][column] = cosine * along_y + negated_sine * along_z;
        rows[2][column] = sine * along_y + cosine * along_z;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_locally_around_y(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto& row : rows) {
        auto along_x = row[0];
        auto along_z = row[2];
        row[0] = along_x * cosine - along_z * sine;
        row[2] = along_x * sine + along_z * cosine;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_globally_around_y(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto column = 0; column < 4; ++column) {
        auto along_x = rows[0][column];
        auto along_z = rows[2][column];
        rows[0][column] = cosine * along_x + sine * along_z;
        rows[2][column] = -sine * along_x + cosine * along_z;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_locally_around_z(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto& row : rows) {
        auto along_x = row[0];
        auto along_y = row[1];
        row[0] = along_x * cosine + along_y * sine;
        row[1] = along_y * cosine + -along_x * sine;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::rotate_globally_around_z(Real angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    auto negated_sine = -sine;
    for (auto column = 0; column < 4; ++column) {
        auto along_x = rows[0][column];
        auto along_y = rows[1][column];
        rows[0][column] = cosine * along_x + negated_sine * along_y;
        rows[1][column] = sine * along_x + cosine * along_y;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::normal_matrix_into(Matrix4x3rm& normal) const {
    if (this == &normal) {
        auto const copy = *this;
        copy.invert_affine_into(normal);
    } else {
        invert_affine_into(normal);
    }
    normal.transpose_rotation();
    normal.rows[0][3] = Real(0);
    normal.rows[1][3] = Real(0);
    normal.rows[2][3] = Real(0);
}

template <typename Real>
void Matrix4x3rm<Real>::normalize_axes() {
    constexpr auto MINIMUM_LENGTH = static_cast<Real>(0x1p-22f);
    auto const x_first = rows[0][0];
    auto const x_second = rows[1][0];
    auto const x_third = rows[2][0];
    auto const y_first = rows[0][1];
    auto const y_second = rows[1][1];
    auto const y_third = rows[2][1];
    auto const z_first = rows[0][2];
    auto const z_second = rows[1][2];
    auto const z_third = rows[2][2];
    auto x_squared = x_second * x_second;
    x_squared = x_first * x_first + x_squared;
    x_squared = x_third * x_third + x_squared;
    auto const x_length = std::sqrt(x_squared);
    auto y_squared = y_second * y_second;
    y_squared = y_first * y_first + y_squared;
    y_squared = y_third * y_third + y_squared;
    auto const y_length = std::sqrt(y_squared);
    auto z_squared = z_second * z_second;
    z_squared = z_first * z_first + z_squared;
    z_squared = z_third * z_third + z_squared;
    auto const z_length = std::sqrt(z_squared);
    if (std::fabs(x_length) >= MINIMUM_LENGTH) {
        rows[0][0] = x_first / x_length;
        rows[1][0] = x_second / x_length;
        rows[2][0] = x_third / x_length;
    }
    if (std::fabs(y_length) >= MINIMUM_LENGTH) {
        rows[0][1] = y_first / y_length;
        rows[1][1] = y_second / y_length;
        rows[2][1] = y_third / y_length;
    }
    if (std::fabs(z_length) >= MINIMUM_LENGTH) {
        rows[0][2] = z_first / z_length;
        rows[1][2] = z_second / z_length;
        rows[2][2] = z_third / z_length;
    }
}

template <typename Real>
void Matrix4x3rm<Real>::transpose_rotation() {
    std::swap(rows[0][1], rows[1][0]);
    std::swap(rows[0][2], rows[2][0]);
    std::swap(rows[1][2], rows[2][1]);
}

template <typename Real>
Vector3<Real> Matrix4x3rm<Real>::rotate_vector(Vector3<Real> const& vector) const {
    return {
        .x = rows[0][0] * vector.x + rows[0][1] * vector.y + rows[0][2] * vector.z,
        .y = rows[1][0] * vector.x + rows[1][1] * vector.y + rows[1][2] * vector.z,
        .z = rows[2][0] * vector.x + rows[2][1] * vector.y + rows[2][2] * vector.z,
    };
}

template <typename Real>
Vector3<Real> Matrix4x3rm<Real>::transform_point_xy(Vector2<Real> const& point) const {
    return {
        .x = rows[0][0] * point.x + rows[0][1] * point.y + rows[0][3],
        .y = rows[1][0] * point.x + rows[1][1] * point.y + rows[1][3],
        .z = rows[2][0] * point.x + rows[2][1] * point.y + rows[2][3],
    };
}

template <typename Real>
Vector2<Real> Matrix4x3rm<Real>::transform_planar_point(Vector2<Real> const& point) const {
    return {
        .x = rows[0][0] * point.x + rows[0][1] * point.y + rows[0][3],
        .y = rows[1][0] * point.x + rows[1][1] * point.y + rows[1][3],
    };
}

template <typename Real>
Vector4<Real> Matrix4x3rm<Real>::transform_homogeneous(Vector4<Real> const& vector) const {
    return {
        .x = rows[0][0] * vector.x + rows[0][1] * vector.y + rows[0][2] * vector.z + rows[0][3] * vector.w,
        .y = rows[1][0] * vector.x + rows[1][1] * vector.y + rows[1][2] * vector.z + rows[1][3] * vector.w,
        .z = rows[2][0] * vector.x + rows[2][1] * vector.y + rows[2][2] * vector.z + rows[2][3] * vector.w,
        .w = vector.w,
    };
}

template <typename Real>
Vector3<Real> Matrix4x3rm<Real>::transform_point(Vector3<Real> const& point) const {
    return {
        .x = rows[0][0] * point.x + rows[0][1] * point.y + rows[0][2] * point.z + rows[0][3],
        .y = rows[1][0] * point.x + rows[1][1] * point.y + rows[1][2] * point.z + rows[1][3],
        .z = rows[2][0] * point.x + rows[2][1] * point.y + rows[2][2] * point.z + rows[2][3],
    };
}

template <typename Real>
Vector3<Real> Matrix4x3rm<Real>::translation() const {
    return {.x = rows[0][3], .y = rows[1][3], .z = rows[2][3]};
}

template <typename Real>
void Matrix4x3rm<Real>::operator*=(Matrix4x3rm const& other) {
    for (auto& row : rows) {
        auto const source = row;
        for (auto column = 0; column < 3; ++column) {
            row[column] = source[0] * other.rows[0][column] + source[1] * other.rows[1][column] + source[2] * other.rows[2][column];
        }
        row[3] = source[0] * other.rows[0][3] + source[1] * other.rows[1][3] + source[2] * other.rows[2][3] + source[3];
    }
}

template <typename Real>
void Matrix4x3rm<Real>::premultiply(Matrix4x3rm const& other) {
    *this = other * *this;
}

template <typename Real>
Matrix4x3rm<Real> Matrix4x3rm<Real>::operator*(Matrix4x3rm const& other) const {
    Matrix4x3rm product;
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 3; ++column) {
            product.rows[row][column] =
                rows[row][0] * other.rows[0][column] + rows[row][1] * other.rows[1][column] + rows[row][2] * other.rows[2][column];
        }
        product.rows[row][3] = rows[row][0] * other.rows[0][3] + rows[row][1] * other.rows[1][3] + rows[row][2] * other.rows[2][3] + rows[row][3];
    }
    return product;
}

template <typename Real>
bool Matrix4x3rm<Real>::operator!=(Matrix4x3rm const& other) const {
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 4; ++column) {
            if (rows[row][column] != other.rows[row][column]) {
                return true;
            }
        }
    }
    return false;
}

template <typename Real>
bool Matrix4x3rm<Real>::differs_bitwise(Matrix4x3rm const& other) const {
    return std::memcmp(rows.data(), other.rows.data(), sizeof(rows)) != 0;
}

template <>
Matrix4x3rm<float> Matrix4x3rm<float>::operator*(Matrix4x3rm<float> const& other) const {
    Matrix4x3rm product;
    for (auto row = 0; row < 3; ++row) {
        for (auto column = 0; column < 4; ++column) {
            auto along_x = rows[row][0] * other.rows[0][column];
            auto along_y = rows[row][1] * other.rows[1][column];
            auto along_z = rows[row][2] * other.rows[2][column];
            product.rows[row][column] = along_x + along_y + along_z;
        }
        product.rows[row][3] = rows[row][3] + product.rows[row][3];
    }
    return product;
}

template <>
bool Matrix4x3rm<float>::operator!=(Matrix4x3rm<float> const& other) const {
    return std::memcmp(rows.data(), other.rows.data(), sizeof(rows)) != 0;
}

template struct Matrix4x3rm<float>;
template struct Matrix4x3rm<double>;
}
