#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {

enum class SupportFlag : std::uint32_t {
    generated = 1u << 0,
    level_of_detail = 7u << 1,
    properties = 255u << 4,
    open_start_cap = 1u << 12,
    open_end_cap = 1u << 13,
    absolute_roll = 1u << 14,
    roll_mode = 3u << 14,
    open_caps_for_lods = 1u << 16,
    dims_tunnel = 1u << 17,
    display_bolts = 1u << 18,
    visited = 1u << 31,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SupportFlag> = true;

namespace nolimits {

SupportFlag support_flags_from_properties(std::uint32_t properties);
SupportFlag support_flags_from_lod(std::int32_t lod);

}
