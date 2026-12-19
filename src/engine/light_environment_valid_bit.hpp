#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {
enum class LightEnvironmentValidBit : std::uint8_t {
    enabled = 0x1,
    position = 0x2,
    secondary_color = 0x4,
    color = 0x8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::LightEnvironmentValidBit> = true;
