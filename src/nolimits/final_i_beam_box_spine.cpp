#include "nolimits/final_i_beam_box_spine.hpp"

#include "nolimits/rail_profile.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_profile_sweep.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr auto BEVEL_INSET = 0.29289323F;
constexpr auto DIAGONAL = 0.70710677F;
}

void FinalIBeamBoxSpine::build(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
                               TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, double length, double start_position,
                               double end_position, double texture_length, float width, float height, float wall_thickness, float lateral_offset,
                               float vertical_offset, std::int32_t level) {
    auto const track_length = track->trace_length(TrackTrace::center);
    RailProfile profile;
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, static_cast<double>(lateral_offset));
    if (count < 1 || !(sweep.length > 0.001)) {
        return;
    }
    auto const half_width = width * 0.5F;
    auto const half_height = height * 0.5F;
    auto const half_web = wall_thickness * 0.5F;
    auto const flange_top = half_height - wall_thickness;
    auto const flange_bottom = wall_thickness - half_height;
    if (settings->beveled_corners) {
        auto const bevel = std::min(height / 5.0F, std::min(width / 5.0F, wall_thickness));
        auto const bevel_inset = bevel * BEVEL_INSET;
        auto const top_left = profile.add_point({.x = -half_width, .y = half_height}, {}, 0.0F);
        auto const top_right = profile.add_point({.x = half_width, .y = half_height}, {}, 0.0F);
        auto const upper_right_lip = profile.add_point({.x = half_width, .y = flange_top}, {}, 0.0F);
        auto const upper_right_bevel_start = profile.add_point({.x = half_web + bevel, .y = flange_top}, {}, 0.0F);
        profile.set_point_normal(upper_right_bevel_start, {.x = 0.0F, .y = -1.0F});
        auto const upper_right_bevel_middle = profile.add_point({.x = half_web + bevel_inset, .y = flange_top - bevel_inset}, {}, 0.0F);
        profile.set_point_normal(upper_right_bevel_middle, {.x = DIAGONAL, .y = -DIAGONAL});
        auto const upper_right_bevel_end = profile.add_point({.x = half_web, .y = flange_top - bevel}, {}, 0.0F);
        profile.set_point_normal(upper_right_bevel_end, {.x = 1.0F, .y = 0.0F});
        auto const lower_right_bevel_start = profile.add_point({.x = half_web, .y = flange_bottom + bevel}, {}, 0.0F);
        profile.set_point_normal(lower_right_bevel_start, {.x = 1.0F, .y = 0.0F});
        auto const lower_right_bevel_middle = profile.add_point({.x = half_web + bevel_inset, .y = flange_bottom + bevel_inset}, {}, 0.0F);
        profile.set_point_normal(lower_right_bevel_middle, {.x = DIAGONAL, .y = DIAGONAL});
        auto const lower_right_bevel_end = profile.add_point({.x = half_web + bevel, .y = flange_bottom}, {}, 0.0F);
        profile.set_point_normal(lower_right_bevel_end, {.x = 0.0F, .y = 1.0F});
        auto const lower_right_lip = profile.add_point({.x = half_width, .y = flange_bottom}, {}, 0.0F);
        auto const bottom_right = profile.add_point({.x = half_width, .y = -half_height}, {}, 0.0F);
        auto const bottom_left = profile.add_point({.x = -half_width, .y = -half_height}, {}, 0.0F);
        auto const lower_left_lip = profile.add_point({.x = -half_width, .y = flange_bottom}, {}, 0.0F);
        auto const lower_left_bevel_start = profile.add_point({.x = -half_web - bevel, .y = flange_bottom}, {}, 0.0F);
        profile.set_point_normal(lower_left_bevel_start, {.x = 0.0F, .y = 1.0F});
        auto const lower_left_bevel_middle = profile.add_point({.x = -half_web - bevel_inset, .y = flange_bottom + bevel_inset}, {}, 0.0F);
        profile.set_point_normal(lower_left_bevel_middle, {.x = -DIAGONAL, .y = DIAGONAL});
        auto const lower_left_bevel_end = profile.add_point({.x = -half_web, .y = flange_bottom + bevel}, {}, 0.0F);
        profile.set_point_normal(lower_left_bevel_end, {.x = -1.0F, .y = 0.0F});
        auto const upper_left_bevel_start = profile.add_point({.x = -half_web, .y = flange_top - bevel}, {}, 0.0F);
        profile.set_point_normal(upper_left_bevel_start, {.x = -1.0F, .y = 0.0F});
        auto const upper_left_bevel_middle = profile.add_point({.x = -half_web - bevel_inset, .y = flange_top - bevel_inset}, {}, 0.0F);
        profile.set_point_normal(upper_left_bevel_middle, {.x = -DIAGONAL, .y = -DIAGONAL});
        auto const upper_left_bevel_end = profile.add_point({.x = -half_web - bevel, .y = flange_top}, {}, 0.0F);
        profile.set_point_normal(upper_left_bevel_end, {.x = 0.0F, .y = -1.0F});
        auto const upper_left_lip = profile.add_point({.x = -half_width, .y = flange_top}, {}, 0.0F);
        profile.add_triangle(top_right, upper_right_bevel_start, upper_right_lip);
        profile.add_triangle(top_left, upper_left_lip, upper_left_bevel_end);
        profile.add_quad(top_left, upper_left_bevel_end, upper_right_bevel_start, top_right);
        profile.add_quad(upper_left_bevel_end, upper_left_bevel_middle, upper_right_bevel_middle, upper_right_bevel_start);
        profile.add_quad(upper_left_bevel_middle, upper_left_bevel_start, upper_right_bevel_end, upper_right_bevel_middle);
        profile.add_quad(upper_left_bevel_start, lower_left_bevel_end, lower_right_bevel_start, upper_right_bevel_end);
        profile.add_quad(lower_left_bevel_end, lower_left_bevel_middle, lower_right_bevel_middle, lower_right_bevel_start);
        profile.add_quad(lower_left_bevel_middle, lower_left_bevel_start, lower_right_bevel_end, lower_right_bevel_middle);
        profile.add_quad(lower_left_bevel_start, bottom_left, bottom_right, lower_right_bevel_end);
        profile.add_triangle(lower_left_bevel_start, lower_left_lip, bottom_left);
        profile.add_triangle(bottom_right, lower_right_lip, lower_right_bevel_end);
    } else {
        profile.add_point({.x = -half_width, .y = half_height}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = half_height}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = flange_top}, {}, 0.0F);
        profile.add_point({.x = half_web, .y = flange_top}, {}, 0.0F);
        profile.add_point({.x = half_web, .y = flange_bottom}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = flange_bottom}, {}, 0.0F);
        profile.add_point({.x = half_width, .y = -half_height}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = -half_height}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = flange_bottom}, {}, 0.0F);
        profile.add_point({.x = -half_web, .y = flange_bottom}, {}, 0.0F);
        profile.add_point({.x = -half_web, .y = flange_top}, {}, 0.0F);
        profile.add_point({.x = -half_width, .y = flange_top}, {}, 0.0F);
        profile.add_quad(0, 10, 3, 1);
        profile.add_triangle(1, 3, 2);
        profile.add_triangle(0, 11, 10);
        profile.add_quad(10, 9, 4, 3);
        profile.add_quad(9, 7, 6, 4);
        profile.add_triangle(9, 8, 7);
        profile.add_triangle(6, 5, 4);
    }
    profile.translate({.x = lateral_offset, .y = vertical_offset});
    profile.assign_texture_coordinates(static_cast<float>(profile.closed_length() / texture_length * 0.5), 0);
    profile.prepare_edges(false, true);
    sweep_beam_profile(first_source, second_source, track, count, step_count, context, settings, profile, sweep, track_length, texture_length, level);
}

std::unique_ptr<NLFinalRenderElement> FinalIBeamBoxSpine::create(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                                 std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                                 BoxSpineSettings const* settings, double length, double start_position,
                                                                 double end_position, double texture_length, float width, float height,
                                                                 float wall_thickness, float lateral_offset, float vertical_offset, std::int32_t level) {
    auto element = std::make_unique<FinalIBeamBoxSpine>();
    auto const settings_copy = *settings;
    element->build(first_source, second_source, track, count, step_count, context, &settings_copy, length, start_position, end_position, texture_length,
                   width, height, wall_thickness, lateral_offset, vertical_offset, level);
    return element;
}
}
