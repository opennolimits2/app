#pragma once

#include "engine/shared_resource_key.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_slot_build.hpp"

#include <cstdint>

namespace nolimits {
struct BrakeSlotBuildInfo {
    SlotBuildBase lists;
    double gap = 3.3;
    double gap_when_transport_a = 3.3;
    double gap_when_transport_b = 3.3;
    double tie_intersect_gap = 0;
    double tie_intersect_offset = 0;
    double rasc_intersect_gap = 0;
    double rasc_intersect_offset = 0;
    double catwalks_up_intersect_gap = 0;
    double start_end_gap = 1.65;
    BrakeShape shape = BrakeShape::none;
    bool sub_segmentation = false;
    LongSegmentation long_segmentation = LongSegmentation::none;

    void reset();
    void reset_unit();
};
}
