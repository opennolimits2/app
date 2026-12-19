#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {

enum class SplitterMode {
    single = 0,
    left_right = 1,
    top_bottom = 2,
    top_two_bottom = 3,
    left_two_right = 4,
    two_top_bottom = 5,
    two_left_right = 6,
    quad = 7,
};

enum class SplitterAxis {
    horizontal = 1u << 0,
    vertical = 1u << 1,
};

}

template <>
inline constexpr bool is_flag_enum<engine::gui::SplitterAxis> = true;
