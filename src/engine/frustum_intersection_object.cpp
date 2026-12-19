#include "engine/frustum_intersection_object.hpp"

#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/obb_intersection_object.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint64_t FRUSTUM_CORNER_COUNT = 8;
}

bool FrustumIntersectionObject::get_bounds(AxisAlignedBoundingBox* box) const {
    auto const* const corner_data = frustum.corners.data();
    GraphTools::VectorGetVertexPosAt<Vector3<float> const*> source(&corner_data);
    box->set_from_points(FRUSTUM_CORNER_COUNT, &source);
    return true;
}

bool FrustumIntersectionObject::intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* inside) const {
    return box->inside_frustum(&frustum, inside);
}

bool FrustumIntersectionObject::intersects_frustum(Frustum const* other, bool* inside) const {
    auto const result = frusta_intersect(other, &frustum);
    if (result) {
        *inside = false;
    }
    return result;
}

bool FrustumIntersectionObject::intersects_oriented_box(OrientedBoundingBox const* box, bool* inside) const {
    return box->contains(&frustum, inside);
}

bool FrustumIntersectionObject::contains_point(Vector3<float> const* point) const {
    return frustum_contains_point(point, &frustum);
}
}
