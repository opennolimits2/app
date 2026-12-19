#pragma once

#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"

namespace nolimits {
struct TransferParameters {
    double switch_y = 0;
    double y = 0;
    double extra_width = 0;
    double track_mount_y = 0;
    bool track_mount = false;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
