#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct Arrow4DTrackStyle : TrackStyle {
    static constexpr std::int32_t SINGLE_SPINE_SLOT = 0;
    static constexpr std::int32_t SINGLE_SPINE_LOW_STRESS_SLOT = 1;
    static constexpr std::int32_t DOUBLE_SPINE_SLOT = 2;
    static constexpr std::int32_t DOUBLE_SPINE_HIGH_STRESS_SLOT = 3;
    static constexpr std::int32_t TRANSPORT_DEFAULT_SLOT = 4;

    static bool slot_boundary(std::int32_t slot, std::int32_t neighbor);

    std::array<engine::Vector2<float>, 7> rail_points;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    std::int32_t has_feature(std::int32_t kind, Segment const* segment) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    Arrow4DTrackStyle();
};
}
