#pragma once

#include "engine/base_object.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct VekomaMinetrainTrackStyle : TrackStyle {
    struct TieUserObj : engine::BaseObject {
        std::int32_t step_counter = 0;
        bool places_tie_models = true;
        bool places_cross_beams = true;
    };

    std::array<engine::Vector2<float>, 3> rail_points;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t step_count_override(std::int32_t kind, std::uint32_t first, std::uint32_t second, TrackAttachmentMatch const* second_source,
                                     TrackAttachmentMatch const* first_source, double distance, double length) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    VekomaMinetrainTrackStyle();
};
}
