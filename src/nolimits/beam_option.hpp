#pragma once

#include "engine/flags.hpp"

namespace nolimits {

enum class BoxBeamOption {
    noisy_texture = 1u << 1,
    start_cap = 1u << 2,
    end_cap = 1u << 3,
    alternative_texture_axis = 1u << 4,
    octagonal = 1u << 5,
    chamfered = 1u << 6,
};

enum class ProfileBeamOption {
    noisy_texture = 1u << 1,
    start_cap = 1u << 2,
    end_cap = 1u << 3,
    octagonal = 1u << 5,
    chamfered = 1u << 6,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::BoxBeamOption> = true;

template <>
inline constexpr bool is_flag_enum<nolimits::ProfileBeamOption> = true;
