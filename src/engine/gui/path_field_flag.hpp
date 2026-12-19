#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {
enum class PathFieldFlag {
    validated = 1u << 0,
    forbids_blank = 1u << 1,
    forbids_protocol = 1u << 2,
    forbids_directories = 1u << 3,
    base_may_be_empty = 1u << 9,
};
}

template <>
inline constexpr bool is_flag_enum<engine::gui::PathFieldFlag> = true;
