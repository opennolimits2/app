#pragma once

#include "engine/entity_message.hpp"
#include "engine/texture_flag.hpp"

#include <cstdint>
#include <memory>

namespace engine {

struct Texture;

struct EntityMessageGetEntityTex : EntityMessage {
    std::uint32_t value = 0;
    TextureFlag flags = {};
    std::shared_ptr<Texture const> texture;

    EntityMessageGetEntityTex(GameObjectMessageType type, std::uint32_t requested_value, TextureFlag requested_flags)
        : EntityMessage(type), value(requested_value), flags(requested_flags) {
    }
};

}
