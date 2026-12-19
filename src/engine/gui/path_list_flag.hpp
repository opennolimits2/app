#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {
enum class PathListFlag {
    forbids_empty_items = 1u << 1,
    forbids_locators = 1u << 2,
    forbids_directories = 1u << 3,
    at_least_minimum = 1u << 4,
    at_most_maximum = 1u << 5,
    allows_none = 1u << 6,
    exactly_minimum = 1u << 7,
    exactly_maximum = 1u << 8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::gui::PathListFlag> = true;
