#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {

struct ProjectionRange {
    float low;
    float high;
};

struct Triangle {
    std::array<Vector3<float>, 3> vertices;

    bool sweep_axis(Triangle const* second, Vector3<float> const* axis, Vector3<float> const* relative_motion, float* entry_time, float* exit_time,
                    float maximum_distance) const;
    bool sweep_hits_triangle(Vector3<float> const* first_direction, Triangle const* second, Vector3<float> const* second_direction, float* hit_time,
                             float maximum_distance) const;
    bool sweep_hits_box(Matrix4x3rm<float> const* world, AxisAlignedBoundingBox const* box, Vector3<float> const* direction, float* time,
                        Plane<float>* plane) const;
    bool overlaps_box(Matrix4x3rm<float> const* world, AxisAlignedBoundingBox const* box, Plane<float>* plane) const;
    bool clip_to_planes(Plane<float> const* planes, Vector3<float>* clipped_points, std::int32_t* clipped_count) const;
    ProjectionRange range_on(Vector3<float> const& axis) const;
    std::array<Vector3<float>, 3> edges() const;

private:
    static std::uint32_t outside_planes(Plane<float> const* planes, Vector3<float> const& point);
};

}
