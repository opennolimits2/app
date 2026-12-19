#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {

enum class MouseButton : std::uint8_t {
    none = 0,
    left = 1,
    right = 2,
    middle = 3,
};

enum class MouseButtonMask : std::uint8_t {
    left = 0x1,
    right = 0x2,
    middle = 0x4,
};
}

template <>
inline constexpr bool is_flag_enum<engine::MouseButtonMask> = true;
