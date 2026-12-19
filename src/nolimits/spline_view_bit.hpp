#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {
enum class SplineViewBit {
    spline = 1u << 0,
    blocks = 1u << 1,
    radius_comb_xy = 1u << 2,
    radius_comb_single = 1u << 3,
    speed_comb = 1u << 4,
    g_force_comb = 1u << 5,
    time_comb = 1u << 6,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::SplineViewBit> = true;
