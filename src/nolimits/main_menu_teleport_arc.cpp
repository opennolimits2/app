#include "nolimits/main_menu_teleport_arc.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/collision_box.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/scene_query.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {

namespace {

constexpr float ARC_LAUNCH_SPEED = 7.0f;
constexpr float ARC_TIME_STEP = 0.035714287f;
constexpr std::uint32_t ARC_RAY_LAYER_MASK = 0x3b003;
constexpr float WALK_HALF_WIDTH = 0.14f;
constexpr float WALK_HALF_HEIGHT = 0.88f;

}

void trace_teleport_arc(bool fly_view, engine::Vector3<float> const* forward, engine::Vector3<float> const* position, engine::Vector3<float> const* aim,
                        engine::Vector3<float> const* direction, MainMenuTeleportArc* arc, float floor_height) {
    auto& points = arc->points;
    points.clear();
    arc->hit = false;
    arc->marker_valid = false;
    auto const aim_pitch = aim->y;
    auto const steepness = std::pow(std::fabs(aim_pitch), 1.6f);
    auto const flatness = 1.0f - steepness;
    auto const start = *position;
    if (fly_view) {
        auto const reach = flatness * 20.0f + steepness * 0.5f;
        auto const offset_x = forward->x * reach;
        auto const offset_y = forward->y * reach;
        auto const offset_z = reach * forward->z;
        points.emplace_back(start);
        auto const end_x = start.x + offset_x;
        auto const end_y = start.y + offset_y;
        auto const end_z = offset_z + start.z;
        points.emplace_back(engine::Vector3<float>{.x = end_x, .y = end_y, .z = end_z});
        arc->marker_valid = true;
        arc->marker_position = {.x = end_x, .y = end_y, .z = end_z};
        engine::Vector3<float> const displacement = {.x = end_x - start.x, .y = end_y - start.y, .z = end_z - start.z};
        engine::perpendicular(displacement, false, arc->direction);
        return;
    }
    auto x = start.x;
    auto y = start.y;
    auto z = start.z;
    points.emplace_back(start);
    if (y > floor_height) {
        auto const gravity = -(flatness * 1.5f + steepness * 9.81f);
        auto const step_x = aim->x * ARC_LAUNCH_SPEED * ARC_TIME_STEP;
        auto vertical_speed = aim_pitch * ARC_LAUNCH_SPEED;
        auto const step_z = aim->z * ARC_LAUNCH_SPEED * ARC_TIME_STEP;
        while (y > floor_height) {
            vertical_speed = gravity * ARC_TIME_STEP + vertical_speed;
            auto const step_y = vertical_speed * ARC_TIME_STEP;
            x = step_x + x;
            y = step_y + y;
            z = step_z + z;
            points.emplace_back(engine::Vector3<float>{.x = x, .y = y, .z = z});
        }
    }
    auto const count = points.size();
    if (count >= 2) {
        engine::RayIntersection ray(std::numeric_limits<float>::max());
        ray.layer_mask = ARC_RAY_LAYER_MASK;
        ray.trace_flags = engine::SceneQueryMode::skip_non_solid;
        for (std::size_t index = 1; index != count; ++index) {
            auto const origin = points[index - 1];
            auto const target = points[index];
            auto const delta = target - origin;
            auto length = engine::length(delta);
            engine::Vector3<float> segment_direction;
            if (length < 0x1p-22f) {
                length = 0.0f;
            } else {
                segment_direction = delta * (1.0f / length);
            }
            ray.distance = length;
            engine::Ray const segment_ray = {.origin = origin, .direction = segment_direction};
            if (!engine::intersect_scene(&ray, &segment_ray)) {
                continue;
            }
            if (!(ray.distance <= length)) {
                continue;
            }
            arc->hit = true;
            arc->hit_position = ray.hit_position;
            points.resize(index);
            points.emplace_back(ray.hit_position);
            break;
        }
    }
    if (arc->hit != 0) {
        engine::Vector3<float> const down = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
        auto const step_height = 0.4f + 0.01f;
        engine::AxisAlignedBoundingBox box;
        engine::Vector3<float> const maximum = {.x = WALK_HALF_WIDTH, .y = WALK_HALF_HEIGHT, .z = WALK_HALF_WIDTH};
        engine::Vector3<float> const minimum = {.x = -WALK_HALF_WIDTH, .y = -WALK_HALF_HEIGHT, .z = -WALK_HALF_WIDTH};
        box.set_from_minimum_and_maximum(minimum, maximum);
        box.center = arc->hit_position;
        box.center.y = box.half_extents.y + box.center.y;
        box.center.y = step_height + box.center.y;
        engine::SceneQuery query(std::numeric_limits<float>::max());
        query.mode = engine::SceneQueryMode::skip_non_solid;
        engine::CollisionBox oriented;
        oriented.box = {
            .center = box.center,
            .half_extents = box.half_extents,
            .axes = {engine::Vector3<float>{.x = 1.0f}, engine::Vector3<float>{.y = 1.0f}, engine::Vector3<float>{.z = 1.0f}},
        };
        oriented.update_triangles();
        if (engine::query_scene(&oriented, &down, &query) && query.distance != 0.0f && !(query.distance > step_height * 1.1f)) {
            arc->marker_valid = true;
            auto const marker_x = arc->hit_position.x + 0.0f;
            auto const marker_y = (step_height - query.distance) + arc->hit_position.y + 0.003f;
            auto const marker_z = arc->hit_position.z + 0.0f;
            arc->marker_position.x = marker_x;
            arc->marker_position.y = marker_y;
            arc->marker_position.z = marker_z;
        }
    }
    arc->direction = *direction;
}

MainMenuTeleportArc* update_teleport_arc(MainMenuHolder* menu, bool fly_view, engine::Vector3<float> const* forward,
                                         engine::Vector3<float> const* position, engine::Vector3<float> const* aim,
                                         engine::Vector3<float> const* direction, float floor_height, float yaw) {
    auto* const content = menu->content.get();
    auto* const arc = &content->teleport_arc;
    trace_teleport_arc(fly_view, forward, position, aim, direction, arc, floor_height);
    content->apply_teleport_arc(arc, yaw);
    return arc;
}

}
