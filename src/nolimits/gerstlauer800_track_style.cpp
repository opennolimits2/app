#include "nolimits/gerstlauer800_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/zierer_tie_beams.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr BoxBeamOption box_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;

constexpr BoxBeamOption box_options_level_one = BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;

constexpr BoxBeamOption box_options_other_levels = BoxBeamOption::noisy_texture;

constexpr float BEAM_SIZE = 0.0402f;

constexpr float EDGE_X = 0.3015f;

constexpr float EDGE_LOWER = -0.0134f;

constexpr float EDGE_UPPER = 0.0134f;

constexpr float SIDE_START_OUTER_X = 0.22780001f;

constexpr float SIDE_DEPTH = -0.067f;

constexpr float SIDE_INNER_X = 0.0469f;

constexpr float SIDE_INNER_DEPTH = -0.39194998f;

void add_start_frame_beams(TrackMeshContext const* context, BoxBeamOption const* options) {
    auto const inverse = context->inverted_frame();
    auto const& from_frame = context->start_frame;
    auto const& to_frame = context->end_frame;
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -EDGE_X, .y = EDGE_LOWER, .z = EDGE_LOWER}, to_frame,
                       {.x = EDGE_X, .y = EDGE_LOWER, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, 0.0f);
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -SIDE_START_OUTER_X, .y = SIDE_DEPTH, .z = EDGE_LOWER}, to_frame,
                       {.x = -SIDE_INNER_X, .y = SIDE_INNER_DEPTH, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = SIDE_START_OUTER_X, .y = SIDE_DEPTH, .z = EDGE_LOWER}, to_frame,
                       {.x = SIDE_INNER_X, .y = SIDE_INNER_DEPTH, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, -engine::radians(36.0f));
}

void add_first_range_frame_beams(TrackMeshContext const* context, BoxBeamOption const* options) {
    auto const inverse = context->inverted_frame();
    auto const& from_frame = context->first_range_frame;
    auto const& to_frame = context->frame;
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -EDGE_X, .y = EDGE_LOWER, .z = EDGE_LOWER}, to_frame,
                       {.x = EDGE_X, .y = EDGE_LOWER, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, 0.0f);
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -0.2881f, .y = SIDE_DEPTH, .z = EDGE_LOWER}, to_frame,
                       {.x = -SIDE_INNER_X, .y = SIDE_INNER_DEPTH, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
}

void add_second_range_frame_beams(TrackMeshContext const* context, BoxBeamOption const* options) {
    auto const inverse = context->inverted_frame();
    auto const& from_frame = context->frame;
    auto const& to_frame = context->second_range_frame;
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -EDGE_X, .y = EDGE_LOWER, .z = EDGE_LOWER}, to_frame,
                       {.x = EDGE_X, .y = EDGE_LOWER, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, 0.0f);
    context->add_tie_frame_beam(options, inverse, from_frame, {.x = -SIDE_START_OUTER_X, .y = SIDE_DEPTH, .z = EDGE_LOWER}, to_frame,
                       {.x = -0.1742f, .y = SIDE_INNER_DEPTH, .z = EDGE_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE,
                       engine::radians(36.0f));
}
}

void Gerstlauer800TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const range_start = context->at_piece_start;
    auto const range_end = context->at_piece_end;
    auto const odd_step = !(range_start || range_end) && (context->step_index & 1) != 0;
    bool const start_bolts = range_start && !context->open_start;
    bool const end_bolts = range_end && !context->open_end;
    auto const level = context->level;
    auto const level_zero = level == TrackMeshLevel::highest;
    auto const box_options = level_zero ? box_options_level_zero : (level == TrackMeshLevel::high ? box_options_level_one : box_options_other_levels);
    if (context->current_slot != 0) {
        if (range_start) {
            place_model_with_bolts(context, level_zero ? "gerst_800_3tube_start_best.lwo" : "gerst_800_3tube_start_norm.lwo", start_bolts);
            return;
        }
        if (range_end) {
            place_model_with_bolts(context, level_zero ? "gerst_800_3tube_end_best.lwo" : "gerst_800_3tube_end_norm.lwo", end_bolts);
            return;
        }
        if (odd_step) {
            add_start_frame_beams(context, &box_options);
            return;
        }
        place_default_model(context, level_zero ? "gerst_800_3tube_best.lwo" : "gerst_800_3tube_norm.lwo");
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            add_first_range_frame_beams(context, &box_options);
        }
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            add_second_range_frame_beams(context, &box_options);
        }
        return;
    }
    if (odd_step) {
        return;
    }
    if (range_start) {
        place_model_with_bolts(context, level_zero ? "tie800_start_best.lwo" : "tie800_start_norm.lwo", start_bolts);
        return;
    }
    if (range_end) {
        place_model_with_bolts(context, level_zero ? "tie800_end_best.lwo" : "tie800_end_norm.lwo", end_bolts);
        return;
    }
    place_default_model(context, level_zero ? "tie800_best.lwo" : "tie800_norm.lwo");
}

namespace {
constexpr CrossTieFlag cross_tie_flags_800 = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

engine::Vector3<double> Gerstlauer800TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    return {.x = 0, .y = mapped_slot(segment) == 1 ? -0.52 : -0.09, .z = 0};
}

void Gerstlauer800TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot == 1);
}

void Gerstlauer800TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_bobsled/spinnerfrictionbrake");
    apply_brake_consts(info, "gerst_800", FIRST_BRAKE_TYPE_NAME);
}

void Gerstlauer800TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_bobsled/spinnermagbrake");
    apply_brake_consts(info, "gerst_800", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer800TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_bobsled/spinnerfrictiontire");
    apply_transport_consts(info, "gerst_800", FIRST_TRANSPORT_TYPE_NAME);
}

void Gerstlauer800TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_bobsled/spinnermagbrake");
    apply_transport_consts(info, "gerst_800", SECOND_TRANSPORT_TYPE_NAME);
}

void Gerstlauer800TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                     TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                     double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.07f, width,
                                    third_scale, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, static_cast<float>(core.track_width * -0.5), 0.0f);
    add_tube(TubeFlag::mirrored_rail, static_cast<float>(core.track_width * 0.5), 0.0f);
    if (mapped_slot(segment) == 1) {
        add_tube(context->end_flags(), 0.0f, -0.52f);
    }
    auto const weight = spine_weight(segment);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto cross_tie_flags = cross_tie_flags_800;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight) * 0.5, 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

Gerstlauer800TrackStyle::Gerstlauer800TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 0.8) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/gerst_800_trackstyle.xml"));
    rail_points[0] = {.x = 0.4f, .y = 0.0f};
    rail_points[1] = {.x = -0.4f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.525f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_800_two_tube;
    spine_type->scale = 0.219075;
    spine_type->weight = 0.6f;
    spine_type = core.set_spine_type(1, "3 Pipe");
    spine_type->allows_support_cross_ties = false;
    spine_type->kind = RailConnectorPlacementType::gerstlauer_800_three_tube;
    spine_type->scale = 0.27305;
    spine_type->weight = 0.95f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_800_two_tube, 1.2, 0.14, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_800_three_tube, 1.9, 0.09, 0.0);
}
}
