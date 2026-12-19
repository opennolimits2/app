#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {
enum class MultiBrowserEntryFlag {
    permanent = 1u << 0,
    group = 1u << 1,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::MultiBrowserEntryFlag> = true;
