#pragma once

#include "engine/vector.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"

namespace nolimits {
struct ASteeringParameters {
    engine::Vector3<double> coupler_offset = {};
    double zero_gear_offset_z = 0;
    double gear_offset_z = 0;
    double yaw_offset_x = 0;
    double pitch_offset_y = 0;
    double half_wheel_offset_z = 0;
    double steering_bar_offset_x = 0;
    double steering_bar_offset_z = 0;
    bool has_steering_bar = false;
    bool mirrored_zero_gear_steering_bar = false;
    bool switch_pitch_pivot = false;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
