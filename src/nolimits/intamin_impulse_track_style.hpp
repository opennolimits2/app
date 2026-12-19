#pragma once

#include "nolimits/intamin900_track_style.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>

namespace nolimits {
struct IntaminImpulseTrackStyle : Intamin900TrackStyle {
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    IntaminImpulseTrackStyle();
};
}
