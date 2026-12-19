#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"

#include <array>

namespace nolimits {
struct StorageParameters {
    double half_x = 0;
    double lower_y = 0;
    double upper_y = 0;
    double floor_shift_when_transport_a = 0;
    double floor_shift_when_transport_b = 0;
    std::array<double, 8> floor_shifts_when_spine_type = {};

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
