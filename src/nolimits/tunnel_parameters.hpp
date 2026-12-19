#pragma once

#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"

namespace nolimits {
struct TunnelParameters {
    float rect_width = 0;
    float rect_height = 0;
    float rect_center_x = 0;
    float rect_center_y = 0;
    float round_radius = 0;
    float round_center_x = 0;
    float round_center_y = 0;
    bool rect_force_banking = false;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
