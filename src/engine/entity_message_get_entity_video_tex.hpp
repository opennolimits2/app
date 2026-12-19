#pragma once

#include "engine/entity_message.hpp"

#include <cstdint>
#include <memory>

namespace engine {

struct Texture;

struct EntityMessageGetEntityVideoTex : EntityMessage {
    std::uint32_t key = 0;
    std::shared_ptr<Texture const> first_texture;
    std::shared_ptr<Texture const> second_texture;
    std::shared_ptr<Texture const> third_texture;

    EntityMessageGetEntityVideoTex(GameObjectMessageType type, std::uint32_t key) : EntityMessage(type), key(key) {
    }
};

}
