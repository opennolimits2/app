#include "nolimits/scene_object_instance.hpp"

#include "engine/game_object.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/scene_object.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void merge_game_object_bounds(engine::OrientedBoundingBox* bounds, engine::GameObject* object) {
    auto const own_bounds = object->bounding_box;
    if (own_bounds.half_extents.x != 0.0f || own_bounds.half_extents.y != 0.0f || own_bounds.half_extents.z != 0.0f) {
        bounds->merge(own_bounds);
    }
    if (has_flag(object->flags, engine::GameObjectFlag::visible_children)) {
        return;
    }
    auto const& parts = static_cast<engine::MovingObject*>(object)->children;
    auto const count = static_cast<std::int32_t>(parts.size());
    if (count < 1) {
        return;
    }
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        merge_game_object_bounds(bounds, parts[index].get());
    }
}

void merge_game_object_axis_aligned_bounds(engine::AxisAlignedBoundingBox* bounds, engine::GameObject* object) {
    engine::AxisAlignedBoundingBox own_bounds;
    own_bounds.set_from_oriented_box(object->bounding_box);
    if (own_bounds.half_extents.x != 0.0f || own_bounds.half_extents.y != 0.0f || own_bounds.half_extents.z != 0.0f) {
        bounds->merge(own_bounds);
    }
    if (has_flag(object->flags, engine::GameObjectFlag::visible_children)) {
        return;
    }
    auto const& parts = static_cast<engine::MovingObject*>(object)->children;
    auto const count = static_cast<std::int32_t>(parts.size());
    if (count < 1) {
        return;
    }
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        merge_game_object_axis_aligned_bounds(bounds, parts[index].get());
    }
}
}
