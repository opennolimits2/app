#include "nolimits/transport_slot_build_info.hpp"

#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"

namespace nolimits {
void TransportSlotBuildInfo::reset_unit() {
    reset();
    gap = 1.0;
    tie_intersect_gap = 0.0;
    shape = TransportShape::no_object;
}
}
