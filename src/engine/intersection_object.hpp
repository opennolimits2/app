#pragma once

namespace engine {
struct AxisAlignedBoundingBox;
struct Frustum;
struct OrientedBoundingBox;
template <typename Real>
struct Vector3;

struct IntersectionObject {
    virtual ~IntersectionObject() = default;
    virtual bool intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* inside) const = 0;
    virtual bool intersects_frustum(Frustum const* frustum, bool* inside) const = 0;
    virtual bool intersects_oriented_box(OrientedBoundingBox const* box, bool* inside) const = 0;
    virtual bool contains_point(Vector3<float> const* point) const = 0;
    virtual bool get_bounds(AxisAlignedBoundingBox* box) const = 0;
};

}
