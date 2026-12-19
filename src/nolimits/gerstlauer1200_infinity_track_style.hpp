#pragma once

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/gerstlauer1200_track_style.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
struct Gerstlauer1200InfinityTrackStyle : Gerstlauer1200TrackStyle {
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    Gerstlauer1200InfinityTrackStyle();
};
}
