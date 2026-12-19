#include "nolimits/wood_magic_collision_object.hpp"

#include "engine/game_object.hpp"
#include "engine/intersection.hpp"
#include "engine/ray.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/wood_magic.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace nolimits {
namespace {
constexpr double RAY_EXCLUSION_DISTANCE = 8.0;
}

WoodMagicCollisionObject::WoodMagicCollisionObject() : engine::GameObject(engine::GameObjectFlag{}) {
    if (requested_render_layers != 1) {
        requested_render_layers = 1;
        apply_render_layers();
    }
}

WoodMagicCollisionObject::~WoodMagicCollisionObject() {
    while (next != nullptr) {
        next = std::move(next->next);
    }
}

bool WoodMagicCollisionObject::intersects_ray(std::uint32_t, engine::SceneQueryMode const*, engine::Ray const* ray) {
    if (wood_magic_track_index() == static_cast<std::int32_t>(track_index)) {
        auto const delta = std::fabs(wood_magic_collision_distance - distance);
        if (delta < RAY_EXCLUSION_DISTANCE) {
            return false;
        }
        if (wood_magic_track_closed && delta > wood_magic_track_length() - RAY_EXCLUSION_DISTANCE) {
            return false;
        }
    }
    if (!bounding_box.intersect_ray(ray->origin, ray->direction)) {
        return false;
    }
    engine::Vector3<float> const end = {.x = ray->origin.x + ray->direction.x, .y = ray->origin.y + ray->direction.y, .z = ray->origin.z + ray->direction.z};
    engine::Vector3<float> clipped_from;
    engine::Vector3<float> clipped_to;
    return engine::clip_segment_to_planes(&ray->origin, &end, planes.data(), static_cast<std::uint32_t>(planes.size()), &clipped_from, &clipped_to);
}
}
