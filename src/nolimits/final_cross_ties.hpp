#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_list_node.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/cross_tie_flag.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>

namespace nolimits {
struct PathTable;
struct TrackStyle;
struct TrackAttachmentCollection;
struct TrackMeshOutput;
struct TrackAttachmentMatch;
struct TieStepCarry;
struct CreationMeshBuilder;

struct FinalCrossTies : NLFinalRenderElement {
    FinalCrossTies(engine::JobState* job_state, PathTable* render_style, Track const* track, void* unused_argument,
                     TrackSegmentBuildContext const* settings, std::int32_t level, CrossTieFlag* flags, double range_length,
                     double range_begin, double range_end, double segment_length, double margin, engine::BaseObject* options,
                     bool apply_instancing_flags, TrackAttachmentCollection const* attachments, TrackStyle* track_style);

    bool sky_light_varies;
    void build_track_mesh_steps(engine::JobState* job_state, PathTable* render_style, TrackMeshOutput* output, CreationMeshBuilder* builder,
                                Track const* track, double track_length, double begin, double end, double segment_length, double range_begin,
                                double range_length, bool first_requested, bool second_requested, std::int32_t level, CrossTieFlag* flags,
                                TrackSegmentBuildContext const* settings, engine::BaseObject* options, TrackAttachmentMatch const* first_position,
                                TrackAttachmentMatch const* second_position, TieStepCarry* carry, TrackStyle* track_style);
};
}
