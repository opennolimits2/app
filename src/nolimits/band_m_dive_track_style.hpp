#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/band_m_track_style.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
struct BandMDiveTrackStyle : BandMTrackStyle {
    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void build_cross_ties(TrackMeshContext const* context, bool at_start, bool at_end, bool skips_start_bolts, bool skips_end_bolts,
                          bool lowered, bool lift, bool lift_every_step, bool odd_step, CrossTieParams const* options) const override;
    void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const override;
    std::int32_t has_feature(std::int32_t kind, Segment const* segment) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    SpineCenterOffset spine_center_offset(std::int32_t slot) const override;

    BandMDiveTrackStyle();
};
}
