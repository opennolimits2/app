#include "nolimits/view_origin.hpp"

#include "engine/matrix4x4.hpp"
#include "engine/scene_query.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/terrain.hpp"

#include <limits>

namespace nolimits {
namespace {
constexpr auto EYE_HALF_WIDTH = 0.14f;
constexpr auto EYE_HALF_HEIGHT = 0.88f;
constexpr auto GROUND_SWEEP_DEPTH = -557.0f;
}

void ViewOrigin::eye_collision_box(engine::AxisAlignedBoundingBox& box, engine::Vector3<float> const& position) {
    auto const lower = position.y + (-0.71f);
    engine::Vector3<float> const minimum = {.x = position.x + -EYE_HALF_WIDTH, .y = lower + -EYE_HALF_HEIGHT, .z = position.z + -EYE_HALF_WIDTH};
    engine::Vector3<float> const maximum = {.x = position.x + EYE_HALF_WIDTH, .y = lower + EYE_HALF_HEIGHT, .z = position.z + EYE_HALF_WIDTH};
    box.set_from_minimum_and_maximum(minimum, maximum);
}

bool ViewOrigin::snap_to_ground(engine::Vector3<float> const& position, bool adjust_to_terrain, engine::Vector3<float>& snapped, float margin) {
    snapped = position;
    engine::AxisAlignedBoundingBox box;
    eye_collision_box(box, snapped);
    auto const ground_y = snapped.y;
    auto const box_center_y = box.center.y;
    auto const box_half_y = box.half_extents.y;
    engine::SceneQuery query(std::numeric_limits<float>::max());
    query.mode = engine::SceneQueryMode::skip_non_solid;
    engine::AlignedSweep const sweep = {.box = box, .direction = {.x = 0.0f, .y = GROUND_SWEEP_DEPTH, .z = 0.0f}, .reports_initial_overlap = true};
    auto const hit = engine::query_scene_aligned(&sweep, &query);
    auto const bottom_offset = ground_y - (box_center_y - box_half_y);
    auto const keep_above_terrain = [&] {
        auto* const park = Park::instance();
        if (park == nullptr || park->terrain == nullptr) {
            return;
        }
        auto const lowered = snapped.y - bottom_offset;
        if (!(lowered < margin + 0.0f)) {
            return;
        }
        snapped.y = (bottom_offset + 0.0f) + margin;
    };
    auto snapped_to_ground = false;
    if (hit) {
        auto const lifted = snapped.y + margin;
        snapped.y = query.distance * GROUND_SWEEP_DEPTH + lifted;
        snapped_to_ground = true;
        if (adjust_to_terrain) {
            keep_above_terrain();
        }
    } else if (adjust_to_terrain) {
        auto* const park = Park::instance();
        if (park != nullptr && park->terrain != nullptr) {
            engine::Vector3<float> normal;
            park->terrain->height_and_normal_at(snapped, normal, false);
            snapped.y = (bottom_offset + margin) + snapped.y;
            snapped_to_ground = true;
            keep_above_terrain();
        }
    }
    return snapped_to_ground;
}

void clamp_view_origin(ViewOrigin& origin) {
    clamp_to_camera_bounds(origin.position);
    if (origin.tight_ground_margin) {
        ViewOrigin::snap_to_ground(origin.position, true, origin.position, 0.005f);
        return;
    }
    if (origin.loose_ground_margin) {
        ViewOrigin::snap_to_ground(origin.position, true, origin.position, 0.5f);
    }
}

void view_origin_from_angles(engine::Vector3<float> const& position, ViewOrigin& origin, float pitch, float yaw) {
    engine::Matrix4x4<float> rotation;
    rotation.set_rotation_around_y(-yaw);
    rotation.rotate_locally_around_x(-pitch);
    origin.up ={.x = rotation.columns[1].x, .y = rotation.columns[1].y, .z = rotation.columns[1].z};
    origin.direction = {.x = -rotation.columns[2].x, .y = -rotation.columns[2].y, .z = -rotation.columns[2].z};
    origin.position = position;
}
}
