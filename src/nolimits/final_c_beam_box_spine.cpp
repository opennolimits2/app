#include "nolimits/final_c_beam_box_spine.hpp"

#include "nolimits/rail_profile.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_profile_sweep.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto BEVEL_INSET = 0.29289323F;
constexpr auto DIAGONAL = 0.70710677F;
}

void FinalCBeamBoxSpine::build(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
                               TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, double length, double start_position,
                               double end_position, double texture_length, float width, float height, float wall_thickness, float lateral_offset,
                               float vertical_offset, bool mirrored, std::int32_t level) {
    auto const track_length = track->trace_length(TrackTrace::center);
    RailProfile profile;
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, static_cast<double>(lateral_offset));
    auto const half_height = height * 0.5F;
    auto const half_width = width * 0.5F;
    auto const inner_x = half_width - wall_thickness;
    auto const inner_bottom = wall_thickness - half_height;
    auto const inner_top = half_height - wall_thickness;
    if (settings->beveled_corners) {
        auto const bevel = std::min(height / 5.0F, std::min(width / 3.0F, wall_thickness));
        auto const bevel_inset = bevel * BEVEL_INSET;
        auto const top_left = profile.add_point({.x = -half_width, .y = half_height}, {}, 0.0F);
        auto const top_right = profile.add_point({.x = half_width, .y = half_height}, {}, 0.0F);
        auto const bottom_right = profile.add_point({.x = half_width, .y = -half_height}, {}, 0.0F);
        auto const bottom_left = profile.add_point({.x = -half_width, .y = -half_height}, {}, 0.0F);
        auto const bottom_lip = profile.add_point({.x = -half_width, .y = inner_bottom}, {}, 0.0F);
        auto const bottom_bevel_start = profile.add_point({.x = inner_x - bevel, .y = inner_bottom}, {}, 0.0F);
        profile.set_point_normal(bottom_bevel_start, {.x = 0.0F, .y = 1.0F});
        auto const bottom_bevel_middle = profile.add_point({.x = inner_x - bevel_inset, .y = inner_bottom + bevel_inset}, {}, 0.0F);
        profile.set_point_normal(bottom_bevel_middle, {.x = -DIAGONAL, .y = DIAGONAL});
        auto const bottom_bevel_end = profile.add_point({.x = inner_x, .y = inner_bottom + bevel}, {}, 0.0F);
        profile.set_point_normal(bottom_bevel_end, {.x = -1.0F, .y = 0.0F});
        auto const top_bevel_start = profile.add_point({.x = inner_x, .y = inner_top - bevel}, {}, 0.0F);
        profile.set_point_normal(top_bevel_start, {.x = -1.0F, .y = 0.0F});
        auto const top_bevel_middle = profile.add_point({.x = inner_x - bevel_inset, .y = inner_top - bevel_inset}, {}, 0.0F);
        profile.set_point_normal(top_bevel_middle, {.x = -DIAGONAL, .y = -DIAGONAL});
        auto const top_bevel_end = profile.add_point({.x = inner_x - bevel, .y = inner_top}, {}, 0.0F);
        profile.set_point_normal(top_bevel_end, {.x = 0.0F, .y = -1.0F});
        auto const top_lip = profile.add_point({.x = -half_width, .y = inner_top}, {}, 0.0F);
        profile.add_quad(top_left, top_lip, top_bevel_end, top_right);
        profile.add_quad(top_right, top_bevel_start, bottom_bevel_end, bottom_right);
        profile.add_quad(bottom_right, bottom_bevel_start, bottom_lip, bottom_left);
        profile.add_triangle(top_right, top_bevel_end, top_bevel_middle);
        profile.add_triangle(top_right, top_bevel_middle, top_bevel_start);
        profile.add_triangle(bottom_right, bottom_bevel_end, bottom_bevel_middle);
        profile.add_triangle(bottom_right, bottom_bevel_middle, bottom_bevel_start);
    } else {
        profile.add_point({.x = -half_width, .y = half_height}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = half_height}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = -half_height}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = -half_height}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = inner_bottom}, {}, 0.0F);
        profile.add_point({.x = inner_x, .y = inner_bottom}, {}, 0.0F);
        profile.add_point({.x = inner_x, .y = inner_top}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = inner_top}, {}, 0.0F);
        profile.add_triangle(0, 6, 1);
        profile.add_triangle(0, 7, 6);
        profile.add_triangle(1, 6, 2);
        profile.add_triangle(2, 6, 5);
        profile.add_triangle(2, 5, 3);
        profile.add_triangle(5, 4, 3);
    }
    profile.translate({.x = mirrored ? lateral_offset : -lateral_offset, .y = vertical_offset});
    profile.assign_texture_coordinates(static_cast<float>(profile.closed_length() / texture_length * 0.5), 0);
    profile.prepare_edges(!mirrored, true);
    if (count == 0 || !(sweep.length > 0.001)) {
        return;
    }
    sweep_beam_profile(first_source, second_source, track, count, step_count, context, settings, profile, sweep, track_length, texture_length, level);
}
}
