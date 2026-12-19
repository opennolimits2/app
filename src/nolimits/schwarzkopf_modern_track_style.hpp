#pragma once

#include "nolimits/schwarzkopf_classic_track_style.hpp"
#include "nolimits/track_style.hpp"

namespace nolimits {
struct SchwarzkopfModernTrackStyle : SchwarzkopfClassicTrackStyle {
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    SchwarzkopfModernTrackStyle();
};
}
