#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct MackLaunchTrackStyle : TrackStyle {
    std::array<engine::Vector2<float>, 5> rail_points;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const override;
    void build_diagonal_tie_step(TrackMeshContext const* context, bool rotated, bool first_narrow, bool second_narrow,
                                 engine::Matrix4x3rm<float> const* from_frame, engine::Matrix4x3rm<float> const* to_frame, bool places_center_diagonal,
                                 bool places_side_diagonals) const;

    MackLaunchTrackStyle();

private:
    void build_end_tie(TrackMeshContext const* context, bool at_end) const;
    void build_transfer_diagonals(TrackMeshContext const* context, bool rising, engine::Matrix4x3rm<float> const* from_frame,
                                  engine::Matrix4x3rm<float> const* to_frame) const;
    void build_lift_tie(TrackMeshContext const* context, float height) const;
    void build_lift_diagonals(TrackMeshContext const* context, engine::Matrix4x3rm<float> const* from_frame,
                              engine::Matrix4x3rm<float> const* to_frame) const;
    static engine::Matrix4x3rm<float> side_diagonal_frame(engine::Matrix4x3rm<float> const* from_frame, engine::Matrix4x3rm<float> const* to_frame,
                                                          bool first_narrow, bool second_narrow, bool rotated, bool positive);
    static BoxBeamOption tie_beam_options(TrackMeshLevel level);
};
}
