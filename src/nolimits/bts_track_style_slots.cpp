#include "nolimits/bts_spike_dragster_track_style.hpp"

#include "nolimits/bts_spike_vertical_track_style.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr float TUBE_RADIUS = 0.08f;
constexpr CrossTieFlag cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ties_at_ends | CrossTieFlag::level_zero_color_map;

template <std::size_t count>
engine::Vector2<float> const*rail_position_up_to(std::array<engine::Vector2<float>, count> const& rail_points, std::uint32_t index, std::uint32_t last) {
    if (index > last) {
        return nullptr;
    }
    return &rail_points[index];
}

}

namespace {

void add_cross_ties_without_options(TrackLodSetScope& lod_set, engine::JobState* job_state, PathTable* table, Track const* track,
                                    Segment const* segment, TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                    double piece_end, double factor) {
    auto const scale = segment->tie_spacing_factor();
    auto flags = cross_tie_flags;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &flags, nullptr, piece_length, piece_start, piece_end,
                                   scale * factor, 0.0);
}

}

engine::Vector2<float> const*BTSSpikeDragsterTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(rail_points, index, 1);
}

void BTSSpikeDragsterTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                        TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                        double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto x_rail_flags = TubeFlag::x_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &x_rail_flags, piece_length, piece_start, piece_end, TUBE_RADIUS, 0.0f, 0.0f,
                                0.0, 0.0);
    auto spine_flags = TubeFlag::spine;
    lod_set.set().add_tube_lods(job_state, table, track, context, &spine_flags, piece_length, piece_start, piece_end,
                                0.053f, 0.0f, -0.5f, 0.0, 0.0);
    add_cross_ties_without_options(lod_set, job_state, table, track, segment, context, piece_length, piece_start, piece_end,
                                   0.8);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

engine::Vector2<float> const*BTSSpikeVerticalTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(rail_points, index, 2);
}

void BTSSpikeVerticalTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                        TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                        double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto rail_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &rail_flags, piece_length, piece_start, piece_end, TUBE_RADIUS, -0.5f, 0.0f,
                                0.0, 0.0);
    auto spine_flags = TubeFlag::spine;
    lod_set.set().add_tube_lods(job_state, table, track, context, &spine_flags, piece_length, piece_start, piece_end, TUBE_RADIUS, 0.0f, 0.0f,
                                0.0, 0.0);
    auto mirrored_rail_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &mirrored_rail_flags, piece_length, piece_start, piece_end, TUBE_RADIUS, 0.5f, 0.0f,
                                0.0, 0.0);
    add_cross_ties_without_options(lod_set, job_state, table, track, segment, context, piece_length, piece_start, piece_end,
                                   0.6);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

}
