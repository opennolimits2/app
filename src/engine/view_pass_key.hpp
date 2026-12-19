#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {

enum class ViewPassFlag : std::uint8_t {
    reflection = 0x1,
    refraction = 0x2,
    cube_capture = 0x4,
    focused = 0x8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ViewPassFlag> = true;

namespace engine {

struct alignas(2) ViewPassKey {
    std::uint8_t view_index = 0;
    ViewPassFlag flags{};

    std::uint16_t packed() const {
        return static_cast<std::uint16_t>(view_index | static_cast<std::uint16_t>(flags) << 8);
    }
};

}
