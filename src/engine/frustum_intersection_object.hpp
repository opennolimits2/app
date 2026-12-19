#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/frustum.hpp"
#include "engine/intersection_object.hpp"
#include "engine/oriented_bounding_box.hpp"

namespace engine {

struct FrustumIntersectionObject : IntersectionObject {
    Frustum frustum;

    explicit FrustumIntersectionObject(Frustum const& bounds) : frustum(bounds) {}

    bool intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* inside) const override;
    bool intersects_frustum(Frustum const* other, bool* inside) const override;
    bool intersects_oriented_box(OrientedBoundingBox const* box, bool* inside) const override;
    bool contains_point(Vector3<float> const* point) const override;
    bool get_bounds(AxisAlignedBoundingBox* box) const override;
};

}
