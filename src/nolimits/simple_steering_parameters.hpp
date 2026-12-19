#pragma once

#include "engine/vector.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"

namespace nolimits {
struct SimpleSteeringParameters {
    engine::Vector3<double> coupler_offset = {};
    double zero_gear_offset_z = 0;
    double gear_offset_z = 0;
    double pitch_offset_y = 0;
    double half_wheel_offset_z = 0;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
