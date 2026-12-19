#pragma once

#include "engine/flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
enum class DisplayModeFlag : std::uint32_t {
    native = 0x1,
    default_mode = 0x2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::DisplayModeFlag> = true;

namespace engine {
struct DisplayMode {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t bits_per_pixel = 0;
    std::uint32_t refresh_rate_numerator = 0;
    std::uint32_t refresh_rate_denominator = 0;
    DisplayModeFlag flags = {};
};

struct DisplayModeLess {
    bool operator()(DisplayMode const& left, DisplayMode const& right) const;
};

std::int32_t display_mode_refresh_rate(DisplayMode const& mode);
std::string display_mode_text(DisplayMode const& mode);
}
