#include "engine/plane_test_intersection_object.hpp"

#include "engine/allege.hpp"
#include "engine/engine.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/shadow_manager.hpp"

#include <cstdint>

namespace engine {
bool PlaneTestIntersectionObject::accepts(PlaneSideTest type, std::int32_t side, bool* inside) {
    switch (type) {
    case PlaneSideTest::side_zero:
        if (side != 0) {
            return false;
        }
        break;
    case PlaneSideTest::side_not_positive:
        if (side > 0) {
            return false;
        }
        break;
    case PlaneSideTest::side_negative:
        if (side >= 0) {
            return false;
        }
        break;
    case PlaneSideTest::side_nonzero:
        if (side == 0) {
            return false;
        }
        break;
    case PlaneSideTest::side_positive:
        if (side < 1) {
            return false;
        }
        break;
    case PlaneSideTest::side_not_negative:
        if (side < 0) {
            return false;
        }
        break;
    default:
        ASSERT(false);
        return false;
    }
    *inside = false;
    return true;
}

bool PlaneTestIntersectionObject::intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* inside) const {
    auto const side = box->side_of_plane(plane);
    return accepts(type, side, inside);
}

bool PlaneTestIntersectionObject::intersects_oriented_box(OrientedBoundingBox const* box, bool* inside) const {
    auto const side = box->side_of_plane(plane);
    return accepts(type, side, inside);
}

bool PlaneTestIntersectionObject::intersects_frustum(Frustum const* frustum, bool* inside) const {
    constexpr std::uint64_t FRUSTUM_CORNER_COUNT = 8;
    auto const* const corner_data = frustum->corners.data();
    GraphTools::VectorGetVertexPosAt<Vector3<float> const*> source(&corner_data);
    AxisAlignedBoundingBox bounds;
    bounds.set_from_points(FRUSTUM_CORNER_COUNT, &source);
    bool contained;
    auto const result = intersects_aligned_box(&bounds, &contained);
    if (result) {
        *inside = false;
    }
    return result;
}

bool PlaneTestIntersectionObject::contains_point(Vector3<float> const*) const {
    return false;
}

bool PlaneTestIntersectionObject::get_bounds(AxisAlignedBoundingBox*) const {
    return false;
}
}
