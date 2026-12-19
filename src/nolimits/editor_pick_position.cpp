#include "nolimits/editor_pick_position.hpp"

#include "engine/bounding_volume.hpp"
#include "engine/game_object.hpp"
#include "engine/intersection.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor_snap.hpp"
#include "nolimits/get_terrain_tile_entity_message.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/terrain.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr std::uint32_t terrain_layer_mask = 1;
constexpr std::uint32_t scene_layer_mask = 0x31005;
constexpr auto NEGLIGIBLE_LENGTH = 0x1p-22f;
}

EditorPickPosition pick_editor_position(Park const* park, EditView const* edit_view, PickPositionMode const* mode, engine::Vector3<float> const* point,
                                        float x, float y, float extra_distance) {
    EditorPickPosition result;
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!edit_view->pick_ray(x, y, origin, direction)) {
        return result;
    }
    engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
    auto const mode_bits = *mode;
    EditorSnap snap;
    snap.initialize(edit_view->view_mode.snap != 0 && has_flag(mode_bits, PickPositionMode::snap));
    engine::RayIntersection ray(std::numeric_limits<float>::max());
    bool terrain_hit = false;
    engine::Vector3<float> first_hit = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    auto distance = std::numeric_limits<float>::max();
    if (has_flag(mode_bits, PickPositionMode::terrain_tile)) {
        ray.layer_mask = terrain_layer_mask;
        ray.variant_mask = edit_view->variant_mask;
        ray.trace_flags = engine::SceneQueryMode::skip_non_solid;
        if (engine::intersect_scene(&ray, &cursor_ray)) {
            auto const* object = ray.topmost_object();
            if (object != nullptr) {
                GetTerrainTileEntityMessage message;
                auto const handled = const_cast<engine::GameObject*>(object)->handle_message(&message);
                terrain_hit = handled && message.tile != nullptr;
                if (terrain_hit) {
                    first_hit = ray.hit_position;
                    distance = 0.0f;
                }
            }
        }
        ray.reset(std::numeric_limits<float>::max());
    }
    ray.layer_mask = scene_layer_mask;
    ray.trace_flags = engine::SceneQueryMode::skip_non_solid;
    auto const second_hit_found = engine::intersect_scene(&ray, &cursor_ray);
    engine::Vector3<float> second_hit = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    std::uint8_t on_terrain_tile = 0;
    if (second_hit_found) {
        second_hit = ray.hit_position;
        if (terrain_hit) {
            auto const difference_y = first_hit.y - second_hit.y;
            auto const difference_x = first_hit.x - second_hit.x;
            auto const difference_z = first_hit.z - second_hit.z;
            auto squared = difference_y * difference_y;
            squared = difference_x * difference_x + squared;
            squared = difference_z * difference_z + squared;
            distance = std::sqrt(squared);
            if (!(static_cast<double>(distance) < 0.00001)) {
                auto* const terrain = park != nullptr ? park->terrain.get() : nullptr;
                if (terrain != nullptr) {
                    engine::Vector3<float> clamped = second_hit;
                    clamp_to_park_bounds(clamped);
                    engine::Vector3<float> ground = {.x = clamped.x, .y = 0.0f, .z = clamped.z};
                    engine::Vector3<float> normal;
                    terrain->height_and_normal_at(ground, normal, false);
                    auto const ground_x = clamped.x - second_hit.x;
                    auto const ground_y = ground.y - second_hit.y;
                    auto const ground_z = clamped.z - second_hit.z;
                    auto ground_squared = ground_y * ground_y;
                    ground_squared = ground_x * ground_x + ground_squared;
                    ground_squared = ground_z * ground_z + ground_squared;
                    distance = std::sqrt(ground_squared);
                }
            } else {
                on_terrain_tile = 1;
            }
        }
        if (has_flag(mode_bits, PickPositionMode::terrain_tile)) {
            result.position = second_hit;
            snap.apply(&result.position);
            clamp_to_park_bounds(result.position);
            result.on_terrain_tile = on_terrain_tile;
            result.distance = distance;
            result.hit = 1;
            return result;
        }
    }
    result.position = edit_view->active_view->view_state.ray_point_on_view_plane(&origin, &direction, point);
    clamp_to_park_bounds(result.position);
    if (second_hit_found && has_flag(mode_bits, PickPositionMode::closest_object)) {
        auto const& position = result.position;
        auto const to_position_x = origin.x - position.x;
        auto const to_position_y = origin.y - position.y;
        auto const to_position_z = origin.z - position.z;
        auto position_squared = to_position_y * to_position_y;
        position_squared = to_position_x * to_position_x + position_squared;
        position_squared = to_position_z * to_position_z + position_squared;
        auto const position_distance = std::sqrt(position_squared);
        auto const to_hit_x = second_hit.x - origin.x;
        auto const to_hit_y = second_hit.y - origin.y;
        auto const to_hit_z = second_hit.z - origin.z;
        auto hit_squared = to_hit_y * to_hit_y;
        hit_squared = to_hit_x * to_hit_x + hit_squared;
        hit_squared = to_hit_z * to_hit_z + hit_squared;
        auto const hit_distance = std::sqrt(hit_squared);
        float direction_x = 0.0f;
        float direction_y = 0.0f;
        float direction_z = 0.0f;
        float usable_distance = 0.0f;
        if (!(hit_distance < NEGLIGIBLE_LENGTH)) {
            auto const inverse = 1.0f / hit_distance;
            direction_x = to_hit_x * inverse;
            direction_y = to_hit_y * inverse;
            direction_z = to_hit_z * inverse;
            usable_distance = hit_distance;
        }
        if (usable_distance < position_distance) {
            auto const travel = engine::propagating_maximum(usable_distance - extra_distance, 0.0f);
            auto const scaled_x = direction_x * travel;
            auto const scaled_y = direction_y * travel;
            auto const scaled_z = direction_z * travel;
            result.position = {.x = origin.x + scaled_x, .y = origin.y + scaled_y, .z = origin.z + scaled_z};
        }
    }
    snap.apply(&result.position);
    result.hit = 1;
    return result;
}
}
