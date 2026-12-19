#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct ViewOrigin {
    engine::Vector3<float> position;
    engine::Vector3<float> direction;
    engine::Vector3<float> up;
    bool tight_ground_margin = false;
    bool loose_ground_margin = false;
    bool blend_transition = false;

    static void eye_collision_box(engine::AxisAlignedBoundingBox& box, engine::Vector3<float> const& position);
    static bool snap_to_ground(engine::Vector3<float> const& position, bool adjust_to_terrain, engine::Vector3<float>& snapped, float margin);
};
void clamp_view_origin(ViewOrigin& origin);
void view_origin_from_angles(engine::Vector3<float> const& position, ViewOrigin& origin, float pitch, float yaw);

}
