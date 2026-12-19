#pragma once

#include "engine/intersection_object.hpp"

#include <cstddef>

namespace engine {
struct AxisAlignedBoundingBox;
struct Frustum;
struct OrientedBoundingBox;
template <typename Real>
struct Vector3;
template <typename Real>
struct Vector4;

struct OBBIntersectionObject : IntersectionObject {
    OrientedBoundingBox const* box = nullptr;

    explicit OBBIntersectionObject(OrientedBoundingBox const* bounds) : box(bounds) {}

    bool intersects_aligned_box(AxisAlignedBoundingBox const* bounds, bool* inside) const override;
    bool intersects_frustum(Frustum const* frustum, bool* inside) const override;
    bool intersects_oriented_box(OrientedBoundingBox const* other, bool* inside) const override;
    bool contains_point(Vector3<float> const* point) const override;
    bool get_bounds(AxisAlignedBoundingBox* bounds) const override;
};
}
