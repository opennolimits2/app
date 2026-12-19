#pragma once

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/intersection_object.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine {
struct PlaneTestIntersectionObject : IntersectionObject {
    Plane<float> plane;
    PlaneSideTest type = PlaneSideTest::none;

    PlaneTestIntersectionObject(Vector4<float> const& test_plane, PlaneSideTest test_type)
        : plane{.normal = {.x = test_plane.x, .y = test_plane.y, .z = test_plane.z}, .offset = test_plane.w}, type(test_type) {}

    bool intersects_aligned_box(AxisAlignedBoundingBox const* box, bool* inside) const override;
    bool intersects_frustum(Frustum const* frustum, bool* inside) const override;
    bool intersects_oriented_box(OrientedBoundingBox const* box, bool* inside) const override;
    bool contains_point(Vector3<float> const* point) const override;
    bool get_bounds(AxisAlignedBoundingBox* box) const override;

private:
    static bool accepts(PlaneSideTest type, std::int32_t side, bool* inside);
};
}
