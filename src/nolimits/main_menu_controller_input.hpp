#pragma once

#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
enum class PointerFlag {
    first_pointer = 1u << 0,
    second_pointer = 1u << 1,
    first_stick = 1u << 2,
    second_stick = 1u << 3,
};

inline bool has_pointer_flag(std::uint32_t flags, PointerFlag flag) {
    return (flags & static_cast<std::uint32_t>(flag)) != 0;
}

struct MainMenuControllerInput {
    std::uint16_t pointer_flags = 0;
    std::uint16_t previous_pointer_flags = 0;
    std::uint16_t buttons = 0;
    std::uint16_t previous_buttons = 0;
    std::uint16_t flags = 0;
    std::uint16_t released = 0;
    engine::Vector2<float> first_stick;
    engine::Vector2<float> second_stick;
};
}
