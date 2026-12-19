#include "nolimits/brake_slot_build_info.hpp"

#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"

namespace nolimits {
void BrakeSlotBuildInfo::reset_unit() {
    reset();
    gap = 1.0;
    gap_when_transport_a = 1.0;
    gap_when_transport_b = 1.0;
    tie_intersect_gap = 0.0;
    shape = BrakeShape::no_object;
}
}
