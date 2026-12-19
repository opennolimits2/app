#pragma once

#include "engine/flags.hpp"

#include <array>
#include <cstdint>

namespace engine {
enum class ColorChannelMask : std::uint8_t {
    red = 0x1,
    green = 0x2,
    blue = 0x4,
    alpha = 0x8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ColorChannelMask> = true;

namespace engine {
inline constexpr std::array<ColorChannelMask, 4> COLOR_CHANNELS = {ColorChannelMask::red, ColorChannelMask::green, ColorChannelMask::blue,
                                                                  ColorChannelMask::alpha};
inline constexpr ColorChannelMask ALL_COLOR_CHANNELS = ColorChannelMask::red | ColorChannelMask::green | ColorChannelMask::blue | ColorChannelMask::alpha;
}
