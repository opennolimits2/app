#pragma once

#include "engine/vector.hpp"

#include <array>

namespace engine {

template <typename Component>
struct Matrix4x4 {
    std::array<Vector4<Component>, 4> columns;

    static Matrix4x4 identity() {
        return {.columns = {{{.x = 1}, {.y = 1}, {.z = 1}, {.w = 1}}}};
    }

    static Matrix4x4 scaling(Component x, Component y, Component z) {
        return {.columns = {{{.x = x}, {.y = y}, {.z = z}, {.w = 1}}}};
    }

    static Matrix4x4 translation(Component x, Component y, Component z) {
        return {.columns = {{{.x = 1}, {.y = 1}, {.z = 1}, {.x = x, .y = y, .z = z, .w = 1}}}};
    }

    void set_rotation_around_x(Component angle);
    void set_rotation_around_y(Component angle);
    void set_rotation_around_z(Component angle);
    void set_perspective(Component field_of_view, Component aspect_ratio, Component near, Component far);
    void set_orthographic(Component left, Component right, Component bottom, Component top, Component near, Component far);
    void set_orthographic_zero_to_one_depth(Component left, Component right, Component bottom, Component top, Component near, Component far);
    void set_frustum_from_tangents(Component left, Component right, Component top, Component bottom, Component near, Component far);
    void set_frustum_from_tangents_zero_to_one_depth(Component left, Component right, Component top, Component bottom, Component near,
                                                     Component far);
    void set_look_at(Component eye_x, Component eye_y, Component eye_z, Component target_x, Component target_y, Component target_z,
                     Component up_x, Component up_y, Component up_z);
    bool invert_similarity_into(Matrix4x4& inverse) const;
    void invert_rigid();
    void translate_locally(Component x, Component y, Component z);
    void translate_globally_xy(Vector2<Component> const& offset);
    void scale_locally(Component x, Component y, Component z);
    void rotate_locally_around_x(Component angle);
    void rotate_locally_around_y(Component angle);
    void rotate_locally_around_z(Component angle);
    Vector3<Component> rotate_vector(Vector3<Component> const& vector) const;
    Vector3<Component> transform_point(Vector3<Component> const& point) const;
    Vector3<Component> transform_point_projective(Vector3<Component> const& point) const;
    Vector4<Component> operator*(Vector4<Component> const& vector) const;
};

template <>
void Matrix4x4<float>::set_look_at(float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z, float up_x,
                                   float up_y, float up_z);

template <>
void Matrix4x4<double>::set_look_at(double eye_x, double eye_y, double eye_z, double target_x, double target_y, double target_z,
                                    double up_x, double up_y, double up_z);

template <>
Vector4<float> Matrix4x4<float>::operator*(Vector4<float> const& vector) const;

}
