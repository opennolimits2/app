#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct RailroadTrackStyle : TrackStyle {
    std::array<engine::Vector2<float>, 2> rail_points;

    engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const override;
    engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const override;
    void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                              double piece_length, double piece_start, double piece_end, double accumulated_length) const override;
    void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const override;
    void build_tie_step(TrackMeshContext const* context) const override;
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;
    std::int32_t has_feature(std::int32_t kind, Segment const* segment) const override;

    RailroadTrackStyle();
    void place_connector(TrackMeshContext* context, engine::FilePath const& model_path, ModelPlacementParameters const& parameters,
                         engine::Matrix4x3rm<float> local, float ratio) const;
};
}
