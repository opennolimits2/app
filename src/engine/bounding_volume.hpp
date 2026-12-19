#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {

struct DynamicDraw;
struct Frustum;
struct OrientedBoundingBox;
struct PlaneExtent;
struct Triangle;

template <typename Real>
struct Plane;

inline void extend_extent(float value, float& minimum, float& maximum) {
    auto const next_minimum = value > maximum ? minimum : (!(value < minimum) ? minimum : value);
    auto const next_maximum = value > maximum ? value : maximum;
    minimum = next_minimum;
    maximum = next_maximum;
}

namespace GraphTools {
struct GetVertexPosAt;
}

struct AxisAlignedBoundingBox;

bool axis_interval_rejects(float* entry_time, float* exit_time, float low_limit, float high_limit, float low, float high, float speed,
                           float maximum_distance);

template <typename Real>
struct Plane {
    Vector3<Real> normal;
    Real offset = 0;

    static Plane from_vector(Vector4<Real> const& vector) {
        return {.normal = {.x = vector.x, .y = vector.y, .z = vector.z}, .offset = vector.w};
    }

    void set_from_points(Vector3<Real> const& first, Vector3<Real> const& second, Vector3<Real> const& third, bool normalize);

    Vector3<Real> projected(Vector3<Real> const& point) const {
        auto const distance = normal.x * point.x + normal.y * point.y + normal.z * point.z + offset;
        return point - normal * distance;
    }
};

template <>
void Plane<double>::set_from_points(Vector3<double> const& first, Vector3<double> const& second, Vector3<double> const& third, bool normalize);

template <>
void Plane<float>::set_from_points(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, bool normalize);

inline float plane_distance(Plane<float> const& plane, Vector3<float> const& point) {
    return plane.normal.x * point.x + plane.normal.y * point.y + plane.normal.z * point.z + plane.offset;
}

inline float plane_distance_stepwise(Plane<float> const& plane, Vector3<float> const& point) {
    auto const weighted_y = plane.normal.y * point.y;
    auto sum = plane.normal.x * point.x + weighted_y;
    sum = plane.normal.z * point.z + sum;
    return plane.offset + sum;
}
}
