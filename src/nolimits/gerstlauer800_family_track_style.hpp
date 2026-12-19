#pragma once

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/gerstlauer800_track_style.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
struct Gerstlauer800FamilyTrackStyle : Gerstlauer800TrackStyle {
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    Gerstlauer800FamilyTrackStyle();
};
}
