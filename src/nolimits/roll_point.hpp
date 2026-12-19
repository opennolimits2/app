#pragma once

#include "nolimits/pick_change_flags.hpp"
#include "nolimits/track_point.hpp"

namespace nolimits {
struct RollPoint;

struct RollPoint : TrackPoint {
    RollPoint(double vertex_span_position, double angle_in_degrees, bool vertical, bool strict);
    PickChangeFlags modification_flags() const override;
    RollPoint* as_roll_point() override;
    void copy_state_from(RollPoint* source);

    double angle_in_degrees = 0;
    bool vertical = false;
    bool strict = false;
    bool is_track_start = false;
    bool is_track_end = false;
};
}
