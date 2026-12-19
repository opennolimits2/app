#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct DynamicDraw;
struct Frustum;
struct OrientedBoundingBox;
struct PlaneExtent;

template <typename Real>
struct Plane;

namespace GraphTools {
struct GetVertexPosAt;
}

struct AxisAlignedBoundingBox;

struct AxisAlignedBoundingBox {
    Vector3<float> center;
    Vector3<float> half_extents;

    void set_from_minimum_and_maximum(Vector3<float> const& minimum, Vector3<float> const& maximum);
    void set_from_points(std::uint64_t count, GraphTools::GetVertexPosAt* points);
    void set_from_oriented_box(OrientedBoundingBox const& box);
    void merge(AxisAlignedBoundingBox const& other);
    bool is_inside(AxisAlignedBoundingBox const& outer) const;
    AxisAlignedBoundingBox transformed(Matrix4x3rm<float> const& matrix) const;
    std::int32_t side_of_plane(Plane<float> const& plane) const;
    bool sweep_hits_axis_aligned(Vector3<float> const* direction, AxisAlignedBoundingBox const* target, float maximum_distance) const;
    bool sweep_hits_oriented(Vector3<float> const* direction, OrientedBoundingBox const* other, float maximum_distance) const;
    bool overlaps(AxisAlignedBoundingBox const& other) const;
    bool ray_hits(Vector3<float> const* origin, Vector3<float> const* direction) const;
    bool intersects_sphere(Vector4<float> const* sphere) const;
    bool inside_frustum(Frustum const* frustum, bool* inside) const;
    bool ray_hits_within(float maximum_distance, Vector3<float> const* origin, Vector3<float> const* direction) const;
    PlaneExtent aligned_box_plane_extent(Plane<float> const& plane) const;
    bool is_point_inside(Vector3<float> const& point) const;
    float squared_distance_to(Vector3<float> const& point) const;
    void draw_edges(DynamicDraw* draw) const;
};
}
