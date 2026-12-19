#pragma once

#include "engine/entity_message.hpp"

#include <cstdint>

namespace engine {
struct EntityMessageGetObjectLodScaleParams : EntityMessage {
    float near = 0;
    float far = 0;
    bool attenuated = false;

    EntityMessageGetObjectLodScaleParams(GameObjectMessageType type, float near, float far) : EntityMessage(type), near(near), far(far) {
    }
};
}
