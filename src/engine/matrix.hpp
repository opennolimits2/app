#pragma once

#include "engine/vector.hpp"

#include <array>

namespace engine {

template <typename Real>
struct Matrix4x3rm {
    std::array<std::array<Real, 4>, 3> rows = {};

    static Matrix4x3rm identity();

    static Matrix4x3rm from_translation(Vector3<Real> const& position) {
        return {.rows = {{{1, 0, 0, position.x}, {0, 1, 0, position.y}, {0, 0, 1, position.z}}}};
    }

    void set_translation(Vector3<Real> const& position) {
        rows[0][3] = position.x;
        rows[1][3] = position.y;
        rows[2][3] = position.z;
    }

    Matrix4x3rm with_translation(Vector3<Real> const& position) const {
        auto result = *this;
        result.rows[0][3] = position.x;
        result.rows[1][3] = position.y;
        result.rows[2][3] = position.z;
        return result;
    }

    void set_rotation_around_x(Real angle);
    void set_rotation_around_y(Real angle);
    void set_rotation_around_z(Real angle);
    void set_look_at(Real eye_x, Real eye_y, Real eye_z, Real target_x, Real target_y, Real target_z, Real up_x, Real up_y, Real up_z);
    bool is_identity() const;
    bool invert_affine_into(Matrix4x3rm& inverse) const;
    void normal_matrix_into(Matrix4x3rm& normal) const;
    bool invert_similarity_into(Matrix4x3rm& inverse) const;
    void invert_rigid();
    void translate_locally(Real x, Real y, Real z);
    void translate_globally(Vector3<Real> const& offset) {
        rows[0][3] = offset.x + rows[0][3];
        rows[1][3] = offset.y + rows[1][3];
        rows[2][3] = offset.z + rows[2][3];
    }
    void translate_locally_xy(Real x, Real y);
    void scale_globally(Real x, Real y, Real z);
    void scale_rotation(Real factor) {
        for (auto& row : rows) {
            row[0] *= factor;
            row[1] *= factor;
            row[2] *= factor;
        }
    }
    void rotate_locally_around_x(Real angle);
    void rotate_globally_around_x(Real angle);
    void rotate_locally_around_y(Real angle);
    void rotate_globally_around_y(Real angle);
    void rotate_locally_around_z(Real angle);
    void rotate_globally_around_z(Real angle);
    void normalize_axes();
    void transpose_rotation();
    Vector3<Real> rotate_vector(Vector3<Real> const& vector) const;
    Vector3<Real> transform_point_xy(Vector2<Real> const& point) const;
    Vector2<Real> transform_planar_point(Vector2<Real> const& point) const;
    Vector4<Real> transform_homogeneous(Vector4<Real> const& vector) const;
    Vector3<Real> transform_point(Vector3<Real> const& point) const;
    Vector3<Real> translation() const;
    void operator*=(Matrix4x3rm const& other);
    void premultiply(Matrix4x3rm const& other);
    Matrix4x3rm operator*(Matrix4x3rm const& other) const;
    bool operator!=(Matrix4x3rm const& other) const;
    bool differs_bitwise(Matrix4x3rm const& other) const;
};

template <>
Matrix4x3rm<float> Matrix4x3rm<float>::operator*(Matrix4x3rm<float> const& other) const;

template <>
bool Matrix4x3rm<float>::operator!=(Matrix4x3rm<float> const& other) const;

}
