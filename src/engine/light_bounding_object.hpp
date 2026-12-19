#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/frustum.hpp"
#include "engine/intersection_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"

namespace engine {
struct LightBoundingObject : IntersectionObject {
    Vector3<float> center;
    float radius = 0;
    Frustum frustum;
    bool is_unbounded = false;
    bool has_frustum = false;

    Vector4<float> sphere() const {
        return {center.x, center.y, center.z, radius};
    }
    bool intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* contained) const override;
    bool intersects_frustum(Frustum const* view_frustum, bool* contained) const override;
    bool intersects_oriented_box(OrientedBoundingBox const* box, bool* contained) const override;
    bool contains_point(Vector3<float> const* point) const override;
    bool get_bounds(AxisAlignedBoundingBox* box) const override;
    void copy_bounds(LightBoundingObject const& source);
    void fit_frustum_sphere();
    void use_eye_sphere_when_larger(double far_volume, Vector3<float> const& eye, float far_distance);
};
}
