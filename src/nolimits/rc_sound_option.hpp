#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {
enum class RCSoundOption {
    search_extension = 1u << 0,
    stereo = 1u << 1,
    reserved_bit_2 = 1u << 2,
    music = 1u << 3,
    verbose_loading = 1u << 4,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::RCSoundOption> = true;
