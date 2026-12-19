#pragma once

#include "engine/entity_message.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine {

struct EntityMessageSkyboxObjectTestSun : EntityMessage {
    Vector3<float> const* origin = nullptr;
    Vector3<float> const* direction = nullptr;
    std::uint8_t include_water = 0;

    EntityMessageSkyboxObjectTestSun(Vector3<float> const* origin, Vector3<float> const* direction)
        : EntityMessage(GameObjectMessageType::trace), origin(origin), direction(direction) {
    }
};

}
