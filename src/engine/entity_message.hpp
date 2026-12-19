#pragma once

#include "engine/base_object.hpp"
#include "engine/game_object_message.hpp"

#include <cstdint>

namespace engine {

struct EntityMessage : BaseObject {
    void const* identifier = nullptr;
    GameObjectMessageType type = {};

    explicit EntityMessage(GameObjectMessageType type, void const* identifier = nullptr) : identifier(identifier), type(type) {
    }
};

}
