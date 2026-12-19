#include "engine/matrix4x4.hpp"

#include "engine/linear_algebra.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>

namespace engine {
namespace {
template <typename Component>
constexpr std::array<Component Vector4<Component>::*, 3> SPATIAL_COMPONENTS = {&Vector4<Component>::x, &Vector4<Component>::y,
                                                                                &Vector4<Component>::z};

Vector3<float> dispatched_cross(Vector3<float> const& left, Vector3<float> const& right) {
    Vector3<float> product;
    cross(left, right, product);
    return product;
}

template <typename Component, typename CrossProduct>
void look_at(Matrix4x4<Component>& view, Vector3<Component> const& eye, Vector3<Component> const& target, Vector3<Component> const& up,
             CrossProduct cross_product) {
    auto const forward = normalized(target - eye);
    auto const side = normalized(cross_product(forward, normalized(up)));
    auto const upward = cross_product(side, forward);
    view.columns = {{
        {side.x, upward.x, -forward.x, 0},
        {side.y, upward.y, -forward.y, 0},
        {side.z, upward.z, -forward.z, 0},
        {0, 0, 0, 1},
    }};
    view.translate_locally(-eye.x, -eye.y, -eye.z);
}
}

template <typename Component>
void Matrix4x4<Component>::set_rotation_around_x(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    columns = {{{1, 0, 0, 0}, {0, cosine, sine, 0}, {0, -sine, cosine, 0}, {0, 0, 0, 1}}};
}

template <typename Component>
void Matrix4x4<Component>::set_rotation_around_y(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    columns = {{{cosine, 0, -sine, 0}, {0, 1, 0, 0}, {sine, 0, cosine, 0}, {0, 0, 0, 1}}};
}

template <typename Component>
void Matrix4x4<Component>::set_rotation_around_z(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    columns = {{{cosine, sine, 0, 0}, {-sine, cosine, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
}

template <typename Component>
void Matrix4x4<Component>::set_perspective(Component field_of_view, Component aspect_ratio, Component near, Component far) {
    auto depth_range = near - far;
    auto focal_length = static_cast<Component>(1.0 / std::tan(field_of_view * 0.5));
    columns = {{
        {focal_length / aspect_ratio, 0, 0, 0},
        {0, focal_length, 0, 0},
        {0, 0, (near + far) / depth_range, -1},
        {0, 0, (far + far) * near / depth_range, 0},
    }};
}

template <typename Component>
void Matrix4x4<Component>::set_orthographic(Component left, Component right, Component bottom, Component top, Component near, Component far) {
    auto width = right - left;
    auto height = top - bottom;
    auto depth = far - near;
    columns = {{
        {2 / width, 0, 0, 0},
        {0, 2 / height, 0, 0},
        {0, 0, -2 / depth, 0},
        {-(left + right) / width, -(bottom + top) / height, -(near + far) / depth, 1},
    }};
}

template <typename Component>
void Matrix4x4<Component>::set_orthographic_zero_to_one_depth(Component left, Component right, Component bottom, Component top, Component near,
                                                              Component far) {
    auto width = right - left;
    auto height = top - bottom;
    auto depth_range = near - far;
    columns = {{
        {2 / width, 0, 0, 0},
        {0, 2 / height, 0, 0},
        {0, 0, 1 / depth_range, 0},
        {-(left + right) / width, -(bottom + top) / height, near / depth_range, 1},
    }};
}

template <typename Component>
void Matrix4x4<Component>::set_frustum_from_tangents(Component left, Component right, Component top, Component bottom, Component near,
                                                     Component far) {
    auto vertical_scale = 2 / (top + bottom);
    auto horizontal_scale = 2 / (left + right);
    auto depth_range = near - far;
    columns = {{
        {horizontal_scale, 0, 0, 0},
        {0, vertical_scale, 0, 0},
        {(left - right) * horizontal_scale * Component(-0.5), (bottom - top) * vertical_scale * Component(-0.5), (near + far) / depth_range, -1},
        {0, 0, (far + far) * near / depth_range, 0},
    }};
}

template <typename Component>
void Matrix4x4<Component>::set_frustum_from_tangents_zero_to_one_depth(Component left, Component right, Component top, Component bottom,
                                                                       Component near, Component far) {
    auto vertical_scale = 2 / (top + bottom);
    auto horizontal_scale = 2 / (left + right);
    auto depth_range = near - far;
    columns = {{
        {horizontal_scale, 0, 0, 0},
        {0, vertical_scale, 0, 0},
        {(left - right) * horizontal_scale * Component(-0.5), (bottom - top) * vertical_scale * Component(-0.5), far / depth_range, -1},
        {0, 0, near * far / depth_range, 0},
    }};
}

template <>
void Matrix4x4<float>::set_look_at(float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z, float up_x,
                                   float up_y, float up_z) {
    look_at<float>(*this, {.x = eye_x, .y = eye_y, .z = eye_z}, {.x = target_x, .y = target_y, .z = target_z},
                   {.x = up_x, .y = up_y, .z = up_z}, dispatched_cross);
}

template <>
void Matrix4x4<double>::set_look_at(double eye_x, double eye_y, double eye_z, double target_x, double target_y, double target_z,
                                    double up_x, double up_y, double up_z) {
    look_at<double>(*this, {.x = eye_x, .y = eye_y, .z = eye_z}, {.x = target_x, .y = target_y, .z = target_z},
                    {.x = up_x, .y = up_y, .z = up_z}, fused_cross<double>);
}

template <typename Component>
bool Matrix4x4<Component>::invert_similarity_into(Matrix4x4& inverse) const {
    auto squared_scale = columns[0].x * columns[0].x + columns[1].x * columns[1].x + columns[2].x * columns[2].x;
    if (std::abs(squared_scale) < negligible_magnitude<Component>) {
        return false;
    }
    auto inverse_squared_scale = 1 / squared_scale;
    auto const& components = SPATIAL_COMPONENTS<Component>;
    for (std::size_t column = 0; column < components.size(); ++column) {
        for (std::size_t row = 0; row < components.size(); ++row) {
            inverse.columns[column].*components[row] = inverse_squared_scale * (columns[row].*components[column]);
        }
    }
    for (auto component : components) {
        inverse.columns[3].*component = -(inverse.columns[2].*component) * columns[3].z -
                                        (inverse.columns[0].*component * columns[3].x + inverse.columns[1].*component * columns[3].y);
    }
    inverse.columns[0].w = 0;
    inverse.columns[1].w = 0;
    inverse.columns[2].w = 0;
    inverse.columns[3].w = 1;
    return true;
}

template <typename Component>
void Matrix4x4<Component>::invert_rigid() {
    auto const source = columns;
    auto const& translation = source[3];
    auto translated = [&](Vector4<Component> const& axis) {
        return axis.x * -translation.x + axis.y * -translation.y + axis.z * -translation.z;
    };
    columns = {{
        {source[0].x, source[1].x, source[2].x, 0},
        {source[0].y, source[1].y, source[2].y, 0},
        {source[0].z, source[1].z, source[2].z, 0},
        {translated(source[0]), translated(source[1]), translated(source[2]), 1},
    }};
}

template <typename Component>
void Matrix4x4<Component>::translate_locally(Component x, Component y, Component z) {
    columns[3].x += columns[0].x * x + columns[1].x * y + columns[2].x * z;
    columns[3].y += columns[0].y * x + columns[1].y * y + columns[2].y * z;
    columns[3].z += columns[0].z * x + columns[1].z * y + columns[2].z * z;
}

template <typename Component>
void Matrix4x4<Component>::translate_globally_xy(Vector2<Component> const& offset) {
    auto const translation = offset;
    for (auto& column : columns) {
        column.x += translation.x * column.w;
        column.y += translation.y * column.w;
    }
}

template <typename Component>
void Matrix4x4<Component>::scale_locally(Component x, Component y, Component z) {
    columns[0] = columns[0] * x;
    columns[1] = columns[1] * y;
    columns[2] = columns[2] * z;
}

template <typename Component>
void Matrix4x4<Component>::rotate_locally_around_x(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto component : SPATIAL_COMPONENTS<Component>) {
        auto along_y = columns[1].*component;
        auto along_z = columns[2].*component;
        columns[1].*component = along_y * cosine + sine * along_z;
        columns[2].*component = along_z * cosine + sine * -along_y;
    }
}

template <typename Component>
void Matrix4x4<Component>::rotate_locally_around_y(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto component : SPATIAL_COMPONENTS<Component>) {
        auto along_x = columns[0].*component;
        auto along_z = columns[2].*component;
        columns[0].*component = along_x * cosine + sine * -along_z;
        columns[2].*component = along_x * sine + cosine * along_z;
    }
}

template <typename Component>
void Matrix4x4<Component>::rotate_locally_around_z(Component angle) {
    auto sine = std::sin(angle);
    auto cosine = std::cos(angle);
    for (auto component : SPATIAL_COMPONENTS<Component>) {
        auto along_x = columns[0].*component;
        auto along_y = columns[1].*component;
        columns[0].*component = along_x * cosine + sine * along_y;
        columns[1].*component = along_y * cosine + sine * -along_x;
    }
}

template <typename Component>
Vector3<Component> Matrix4x4<Component>::rotate_vector(Vector3<Component> const& vector) const {
    return {
        .x = columns[0].x * vector.x + columns[1].x * vector.y + columns[2].x * vector.z,
        .y = columns[0].y * vector.x + vector.y * columns[1].y + columns[2].y * vector.z,
        .z = columns[0].z * vector.x + vector.y * columns[1].z + columns[2].z * vector.z,
    };
}

template <typename Component>
Vector3<Component> Matrix4x4<Component>::transform_point(Vector3<Component> const& point) const {
    return {
        .x = columns[0].x * point.x + columns[1].x * point.y + columns[2].x * point.z + columns[3].x,
        .y = columns[3].y + (columns[0].y * point.x + point.y * columns[1].y + columns[2].y * point.z),
        .z = columns[3].z + (columns[0].z * point.x + point.y * columns[1].z + columns[2].z * point.z),
    };
}

template <typename Component>
Vector3<Component> Matrix4x4<Component>::transform_point_projective(Vector3<Component> const& point) const {
    auto x = columns[0].x * point.x + columns[1].x * point.y + columns[2].x * point.z + columns[3].x;
    auto y = columns[3].y + (columns[0].y * point.x + point.y * columns[1].y + columns[2].y * point.z);
    auto z = columns[3].z + (columns[0].z * point.x + columns[1].z * point.y + columns[2].z * point.z);
    auto w = columns[3].w + (columns[0].w * point.x + columns[1].w * point.y + columns[2].w * point.z);
    return {.x = x / w, .y = y / w, .z = z / w};
}

template <typename Component>
Vector4<Component> Matrix4x4<Component>::operator*(Vector4<Component> const& vector) const {
    return {
        .x = columns[0].x * vector.x + columns[1].x * vector.y + columns[2].x * vector.z + columns[3].x * vector.w,
        .y = columns[0].y * vector.x + vector.y * columns[1].y + columns[2].y * vector.z + columns[3].y * vector.w,
        .z = columns[0].z * vector.x + vector.y * columns[1].z + columns[2].z * vector.z + columns[3].z * vector.w,
        .w = columns[0].w * vector.x + vector.y * columns[1].w + columns[2].w * vector.z + columns[3].w * vector.w,
    };
}

template <>
Vector4<float> Matrix4x4<float>::operator*(Vector4<float> const& vector) const {
    return (columns[0] * vector.x + columns[1] * vector.y) + (columns[2] * vector.z + columns[3] * vector.w);
}

template struct Matrix4x4<float>;
template struct Matrix4x4<double>;
}
