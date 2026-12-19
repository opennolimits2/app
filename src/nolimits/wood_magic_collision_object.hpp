#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct WoodMagicCollisionObject : engine::GameObject {
    WoodMagicCollisionObject();
    ~WoodMagicCollisionObject() override;
    bool intersects_ray(std::uint32_t layer_mask, engine::SceneQueryMode const* trace_flags, engine::Ray const* ray) override;

    std::uint32_t track_index;
    double distance;
    engine::IntrusivePointer<WoodMagicCollisionObject> next;
    std::array<engine::Plane<float>, 6> planes;
};
}
