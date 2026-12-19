#include "engine/obb_intersection_object.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/frustum.hpp"
#include "engine/oriented_bounding_box.hpp"

namespace engine {
bool OBBIntersectionObject::intersects_aligned_box(AxisAlignedBoundingBox const* bounds, bool* inside) const {
    *inside = false;
    return box->intersects_axis_aligned_box(*bounds);
}

bool OBBIntersectionObject::intersects_frustum(Frustum const* frustum, bool* inside) const {
    *inside = false;
    bool contained;
    return box->contains(frustum, &contained);
}

bool OBBIntersectionObject::intersects_oriented_box(OrientedBoundingBox const* other, bool* inside) const {
    *inside = false;
    return box->overlaps(other);
}

bool OBBIntersectionObject::contains_point(Vector3<float> const* point) const {
    return box->contains_point(point);
}

bool OBBIntersectionObject::get_bounds(AxisAlignedBoundingBox*) const {
    return false;
}
}
