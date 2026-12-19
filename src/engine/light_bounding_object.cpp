#include "engine/light_bounding_object.hpp"

#include "engine/frustum_intersection_object.hpp"
#include "engine/get_vertex_from_frustum.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/obb_intersection_object.hpp"

#include <array>

namespace engine {
bool LightBoundingObject::intersects_frustum(Frustum const* view_frustum, bool* contained) const {
    if (is_unbounded) {
        *contained = true;
        return true;
    }
    if (!view_frustum->intersects_sphere(sphere())) {
        return false;
    }
    if (has_frustum && !frusta_intersect(view_frustum, &frustum)) {
        return false;
    }
    *contained = false;
    return true;
}

bool LightBoundingObject::intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* contained) const {
    if (is_unbounded) {
        *contained = true;
        return true;
    }
    auto const bounding_sphere = sphere();
    if (!box->intersects_sphere(&bounding_sphere)) {
        return false;
    }
    if (has_frustum) {
        return box->inside_frustum(&frustum, contained);
    }
    *contained = false;
    return true;
}

bool LightBoundingObject::contains_point(Vector3<float> const* point) const {
    if (is_unbounded) {
        return true;
    }
    auto const bounding_sphere = sphere();
    auto const x = point->x - bounding_sphere.x;
    auto const y = point->y - bounding_sphere.y;
    auto const z = point->z - bounding_sphere.z;
    auto const squared = x * x + y * y + z * z;
    if (!(squared < bounding_sphere.w * bounding_sphere.w)) {
        return false;
    }
    if (!has_frustum) {
        return true;
    }
    return frustum_contains_point(point, &frustum);
}

bool LightBoundingObject::intersects_oriented_box(OrientedBoundingBox const* box, bool* contained) const {
    if (is_unbounded) {
        *contained = true;
        return true;
    }
    auto const bounding_sphere = sphere();
    if (!box->intersects_sphere(&bounding_sphere)) {
        return false;
    }
    if (has_frustum) {
        return box->contains(&frustum, contained);
    }
    *contained = false;
    return true;
}

bool LightBoundingObject::get_bounds(AxisAlignedBoundingBox* box) const {
    if (is_unbounded) {
        return false;
    }
    if (has_frustum) {
        FrustumIntersectionObject const bounds(frustum);
        return bounds.get_bounds(box);
    }
    box->center = center;
    box->half_extents = {.x = radius, .y = radius, .z = radius};
    return true;
}

void LightBoundingObject::copy_bounds(LightBoundingObject const& source) {
    center = source.center;
    radius = source.radius;
    frustum = source.frustum;
    is_unbounded = source.is_unbounded;
    has_frustum = source.has_frustum;
}

void LightBoundingObject::fit_frustum_sphere() {
    GetVertexFromFrustum const source(&frustum);
    auto fitted = sphere();
    GraphTools::fit_bounding_sphere(fitted, frustum.corners.size(), source);
    center = {fitted.x, fitted.y, fitted.z};
    radius = fitted.w;
}
}
