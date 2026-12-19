#pragma once

#include <cstdint>

namespace engine {

struct PostEffectFlags {
    std::uint16_t effects = 0;
    std::uint8_t blend_weight_shader_type = 0;
};

}
