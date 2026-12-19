#pragma once

#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cstddef>
#include <new>
#include <vector>

namespace engine {

struct MeshBase;
struct RefObject;

}

namespace engine::GraphTools {

void include_in_bounds(Vector3<float> const& point, bool first_point, Vector3<float>& minimum, Vector3<float>& maximum, float margin);

void direction_from_angles(Vector3<float>& direction, float elevation, float azimuth);

bool triangle_angles(double side_a, double side_b, double side_c, double& angle_a, double& angle_b, double& angle_c);

template <typename Real>
void slerp_frames(Matrix4x3rm<Real>& frame, Matrix4x3rm<Real> const& from, Matrix4x3rm<Real> const& to, Real fraction);

template <typename Container>
struct VectorGetVertexPosAt : GetVertexPosAt {
    explicit VectorGetVertexPosAt(Container const* vertices) : vertices(vertices) {}

    Container const* vertices = nullptr;

    Vector3<float> vertex_position_at(std::size_t index) const override {
        return (*vertices)[index];
    }
};

template <>
Vector3<float> VectorGetVertexPosAt<std::vector<Vertex>>::vertex_position_at(std::size_t index) const;

using CornerArray = std::array<Vector3<float>, 8>;

Vector3<float> perpendicular_component(Vector3<float> const& vector, Vector3<float> const& axis, bool axis_normalized);

void fit_bounding_sphere(Vector4<float>& center_and_radius, std::size_t count, GetVertexPosAt const& source);

void get_scale(Matrix4x3rm<float> const& matrix, Vector3<float>& scale);

void fit_oriented_box(OrientedBoundingBox& box, std::size_t count, GetVertexPosAt const& source, MeshBase const* mesh);

void fit_oriented_box_to_points(OrientedBoundingBox& box, std::size_t count, GetVertexPosAt const& source);

void fit_oriented_box_to_triangles(OrientedBoundingBox& box, MeshBase const* mesh, std::size_t count, GetVertexPosAt const& source);

template <typename Component>
void frustum_corners(std::array<Vector3<Component>, 8>& corners, Matrix4x4<Component> const& inverse_view_projection);

}
