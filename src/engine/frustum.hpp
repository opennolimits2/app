#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <span>

namespace engine {

struct DynamicDraw;

struct Frustum {
    std::array<Plane<float>, 6> planes;
    std::array<Vector3<float>, 8> corners;

    void draw_edges(DynamicDraw* draw) const;
    void write_corner_points(std::span<Vector4<float>, 8> points) const;
    void reset();
    void compute_corners(Matrix4x4<float> const& inverse_view_projection);
    void compute_planes();
    bool intersects_sphere(Vector4<float> const& sphere) const;
    void transform_into(Matrix4x3rm<float> const& matrix, Frustum& result) const;
    bool corners_against_planes(Frustum const* corner_frustum, bool* contained) const;
};

bool frustum_contains_point(Vector3<float> const* point, Frustum const* frustum);
bool point_inside_frustum(Vector3<float> const* point, Frustum const* frustum, float margin);
bool frusta_intersect(Frustum const* first, Frustum const* second);

}
