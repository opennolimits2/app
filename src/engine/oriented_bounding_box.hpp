#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct DynamicDraw;
struct Frustum;
struct OrientedBoundingBox;
struct Triangle;

template <typename Real>
struct Plane;
struct AxisAlignedBoundingBox;

struct OrientedBoundingBox {
    Vector3<float> center;
    Vector3<float> half_extents;
    std::array<Vector3<float>, 3> axes;

    void compute_corners(std::array<Vector3<float>, 8>& corners) const;
    OrientedBoundingBox transformed(Matrix4x3rm<float> const& matrix) const;
    std::int32_t side_of_plane(Plane<float> const& plane) const;
    bool is_inside_box(OrientedBoundingBox const& outer) const;
    void merge(OrientedBoundingBox const& other);
    bool sweep_hits_axis_aligned(Vector3<float> const* direction, AxisAlignedBoundingBox const* target, float maximum_distance) const;
    bool sweep_hits_oriented(Vector3<float> const* direction, OrientedBoundingBox const* other, Vector3<float> const* other_direction,
                             float maximum_distance) const;
    bool intersect_ray(Vector3<float> const& origin, Vector3<float> const& direction) const;
    bool intersect_segment(float length, Vector3<float> const& origin, Vector3<float> const& direction) const;
    bool overlaps(OrientedBoundingBox const* second) const;
    bool contains(Frustum const* frustum, bool* inside) const;
    bool intersects_sphere(Vector4<float> const* sphere) const;
    bool intersects_axis_aligned_box(AxisAlignedBoundingBox const& other) const;
    bool overlaps_triangle(Triangle const* triangle) const;
    float squared_distance_to(Vector3<float> const& point) const;
    bool contains_point(Vector3<float> const* point) const;
    void append_corners(std::vector<Vector3<float>>& points) const;
    void draw_edges(DynamicDraw* draw) const;

private:
    bool intersects_oriented_box(OrientedBoundingBox const& second) const;
    static float rotate_and_normalize(Matrix4x3rm<float> const& matrix, Vector3<float> const& axis, Vector3<float>& result);
    static bool separated_along(float offset, float along, float half_extent);
};
}
