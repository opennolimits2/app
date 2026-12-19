#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {

enum class CrossTieFlag : std::uint32_t {
    level_one = 1u << 0,
    level_two = 1u << 1,
    level_three = 1u << 2,
    floored_step_count = 1u << 3,
    ties_at_ends = 1u << 4,
    half_spaced_end_step = 1u << 5,
    odd_step_count = 1u << 6,
    allows_two_steps = 1u << 7,
    ignores_end_attachments = 1u << 8,
    skips_first_step = 1u << 9,
    skips_last_step = 1u << 10,
    step_count_one_modulo_four = 1u << 11,
    local_space = 1u << 12,
    color_map = 1u << 13,
    texture = 1u << 14,
    level_zero_color_map = 1u << 15,
    level_zero_texture = 1u << 16,
    level_one_color_map = 1u << 17,
    level_one_texture = 1u << 18,
    level_two_color_map = 1u << 19,
    level_two_texture = 1u << 20,
    level_three_color_map = 1u << 21,
    level_three_texture = 1u << 22,
    suppresses_skew = 1u << 23,
    skews_end_steps = 1u << 24,
    single_step = 1u << 25,
    level_zero_secondary_mesh = 1u << 26,
    level_one_secondary_mesh = 1u << 27,
    level_two_secondary_mesh = 1u << 28,
    level_three_secondary_mesh = 1u << 29,
    omits_branch_one_connectors = 1u << 30,
    omits_branch_zero_connectors = 1u << 31,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::CrossTieFlag> = true;
