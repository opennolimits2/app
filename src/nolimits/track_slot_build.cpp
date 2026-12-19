#include "nolimits/track_slot_build.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
namespace {
constexpr auto DEFAULT_GAP = 3.3;

}

void BrakeSlotBuildInfo::reset() {
    lists.clear_lists();
    gap = DEFAULT_GAP;
    gap_when_transport_a = DEFAULT_GAP;
    gap_when_transport_b = DEFAULT_GAP;
    shape = BrakeShape::none;
    tie_intersect_gap = 0;
    tie_intersect_offset = 0;
    rasc_intersect_gap = 0;
    rasc_intersect_offset = 0;
    catwalks_up_intersect_gap = 0;
    start_end_gap = 1.65;
    sub_segmentation = false;
    long_segmentation = LongSegmentation::none;
}

void TransportSlotBuildInfo::reset() {
    lists.clear_lists();
    gap = DEFAULT_GAP;
    shape = TransportShape::none;
    tie_intersect_gap = 0;
    tie_intersect_offset = 0;
    rasc_intersect_gap = 0;
    rasc_intersect_offset = 0;
    catwalks_up_intersect_gap = 0;
    start_end_gap = 0.5;
    sub_segmentation = false;
    long_segmentation = LongSegmentation::none;
}

}
