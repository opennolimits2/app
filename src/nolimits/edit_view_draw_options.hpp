#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"

#include <cstdint>

namespace nolimits {
enum class EditViewLayer : std::uint32_t {
    none = 0,
    terrain = 1u << 0,
    scenery = 1u << 2,
    support_nodes = 1u << 3,
    control_polygon = 1u << 5,
    track = 1u << 6,
    vertices = 1u << 7,
    roll_points = 1u << 8,
    separators = 1u << 9,
    additional_points = 1u << 10,
    supports = 1u << 12,
    paths = 1u << 18,
    spline = 1u << 22,
    blocks = 1u << 23,
    radius_comb_xy = 1u << 24,
    radius_comb_single = 1u << 25,
    speed_comb = 1u << 26,
    g_force_comb = 1u << 27,
    time_comb = 1u << 28,
    global_handles = 1u << 30,
    local_handles = 1u << 31,
    always_shown = 0x203be810u | global_handles | local_handles,
    spline_views = spline | blocks | radius_comb_xy | radius_comb_single | speed_comb | g_force_comb | time_comb,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::EditViewLayer> = true;

namespace nolimits {
enum class EditHandleFrame : std::uint32_t {
    global = 1u << 0,
    local = 1u << 1,
};

struct EditViewDrawOptions {
    bool control_polygon = true;
    bool wireframe_track = true;
    bool vertices = true;
    bool roll_points = true;
    bool separators = true;
    bool additional = true;
    bool overlay = false;
    bool terrain = true;
    bool scenery = true;
    bool supports = true;
    bool support_nodes = true;
    bool spaths = true;

    void reset();
};
}
