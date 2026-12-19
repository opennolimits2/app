#include "nolimits/roll_point.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
RollPoint::RollPoint(double vertex_span_position, double angle_in_degrees, bool vertical, bool strict)
    : TrackPoint(vertex_span_position, true),
      angle_in_degrees(angle_in_degrees),
      vertical(vertical),
      strict(strict) {
}

RollPoint* RollPoint::as_roll_point() {
    return this;
}

PickChangeFlags RollPoint::modification_flags() const {
    return {.flags = 0x100};
}
}
