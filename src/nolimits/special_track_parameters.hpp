#pragma once

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_style_id.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct SpecialTrackParameters {
    double connection_offset = 0.4;
    double connection_length = 0.4;
    double switch_one_sided_angle = engine::radians(40.0);
    double switch_one_sided_radius = 6.5;
    double switch_two_sided_angle = engine::radians(30.0);
    double switch_two_sided_radius = 6.5;
    double switch_width = 0;
    double shift_distance = 1.8;
    double vert_rotation_center_offset_y = -0.5;
    double second_cross_tie_shear_factor = 0.5;
    engine::FilePath horz_dual_switch_object;
    engine::FilePath vert_dual_switch_object;
    engine::FilePath vert_single_left_switch_object;
    engine::FilePath vert_single_right_switch_object;
    engine::FilePath horz_single_left_switch_object;
    engine::FilePath horz_single_right_switch_object;
    bool mirrored = false;
    bool horz_dual_switch_object_inverted = false;
    bool vert_switch_objects_inverted = false;
    bool can_switch_track_shift_left_right = true;
    bool can_switch_track_shift_others = true;
    bool can_switch_track_rotate_left_right_horz = false;
    bool can_switch_track_rotate_left_right_vert = false;
    bool can_switch_track_rotate_others_vert = false;
    bool can_switch_track_rotate_others_horz = false;
    bool swing_switch_catwalk = false;
    engine::FilePath tilter_object;
    double tilter_x = 0;
    double tilter_y = 0;
    double tilter_width = 0.4;
    double swing_angle = 0;
    bool fixed_swing_pivot = false;
    bool fixed_swing_angle = false;

    void reset();
    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
    void assign(SpecialTrackParameters const& source);
    void apply_tilter(TrackStyleId style_id);
};
}
