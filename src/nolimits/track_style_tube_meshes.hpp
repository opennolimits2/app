#pragma once

#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style.hpp"

#include <optional>

namespace nolimits {

struct CenterTube {
    float radius;
    float third_scale;
    TubeFlag flags = TubeFlag::spine;
};

inline std::optional<CenterTube> no_center_tube() {
    return std::nullopt;
}

template <typename SegmentLength, typename CenterTubeSource>
void TrackStyle::build_tube_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                             TrackSegmentBuildContext* context, double piece_length, double piece_start, double piece_end, float radius,
                                             CenterTubeSource center_tube, CrossTieFlag cross_tie_flags, SegmentLength segment_length,
                                             engine::BaseObject* cross_tie_options) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto rail_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &rail_flags, piece_length, piece_start, piece_end, radius,
                                static_cast<float>(core.track_width * -0.5), 0.0f, 0.0, 0.0);
    auto mirrored_rail_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &mirrored_rail_flags, piece_length, piece_start, piece_end, radius,
                                static_cast<float>(core.track_width * 0.5), 0.0f, 0.0, 0.0);
    std::optional<CenterTube> const center = center_tube();
    if (center.has_value()) {
        auto center_flags = center->flags;
        lod_set.set().add_tube_lods(job_state, table, track, context, &center_flags, piece_length, piece_start, piece_end, center->radius, 0.0f,
                                    center->third_scale, 0.0, 0.0);
    }
    auto const length = segment_length(segment);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, cross_tie_options, piece_length, piece_start, piece_end,
                                   length, 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

}
