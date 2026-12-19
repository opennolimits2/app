#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {

enum class ConsoleAlert {
    error = 1u << 0,
    warning = 1u << 1,
};

}

template <>
inline constexpr bool is_flag_enum<engine::gui::ConsoleAlert> = true;
