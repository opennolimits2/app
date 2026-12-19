#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct GameObject;
struct Texture;

enum class GameObjectMessageType : std::uint8_t {
    edit_object_bounds = 0,
    trace = 1,
    texture = 2,
    shader_parameters = 3,
    slot_texture = 4,
    object_scale = 5,
    lod_scale = 6,
    object_rotation = 7,
    user_defined = 8,
};

}
