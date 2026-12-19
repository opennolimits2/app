#include "nolimits/monorail_mack_small_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr CrossTieFlag mack_small_cross_tie_flags =
    CrossTieFlag::ties_at_ends | CrossTieFlag::skips_first_step | CrossTieFlag::skips_last_step | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;
}

engine::Vector2<float> const*MonorailMackSmallTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 1);
}

void MonorailMackSmallTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                         TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                         double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    lod_set.set().add_stepped_lods(job_state, table, track, context, piece_length, piece_start, piece_end);
    for (auto const offset : {-0.22f, -0.18f, 0.18f}) {
        auto flags = TubeFlag::spine;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.012f, offset,
                                    -0.225f, 0.0, 0.0);
    }
    auto cross_tie_flags = mack_small_cross_tie_flags;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   1.5, 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void MonorailMackSmallTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, false);
}

engine::Vector3<double> MonorailMackSmallTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.4f);
}

void MonorailMackSmallTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    ModelPlacementParameters parameters;
    if (context->level == TrackMeshLevel::highest) {
        parameters.places_bolts = true;
    }
    engine::FilePath const path("base:data/coasterstyles/monorail_small/crosstie1_best.lwo");
    place_model(context, &path, &parameters);
}

MonorailMackSmallTrackStyle::MonorailMackSmallTrackStyle() : TrackStyle(TrackStyleId::monorail_mack_small, 0.3f) {
    load_style_file(engine::FilePath("monorail_small/trackstyle.xml"));
    rail_points[0] = {.x = 0.0f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.4f};
    core.visible_color_fields = 0xf9;
    core.reset_spine_types();
    auto* const spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 2.0f;
    spine_type->weight_scales_with_segment = false;
}
}
