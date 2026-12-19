#pragma once

#include "engine/base_object.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct VekomaMK1100V2TrackStyle : TrackStyle {
    struct CustomCrossTieParams : engine::BaseObject {
        engine::Matrix4x3rm<float> first_frame;
        engine::Matrix4x3rm<float> second_frame;
        bool places_first_tire_protection;
        bool places_second_tire_protection;
        bool has_brake_ties;
    };

    std::array<engine::Vector2<float>, 6> rail_points;
    bool alternative;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;

    VekomaMK1100V2TrackStyle(TrackStyleId track_style_id);
};
}
