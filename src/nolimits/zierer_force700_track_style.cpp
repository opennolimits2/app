#include "nolimits/zierer_force700_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/section.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/zierer_tie_beams.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr float OUTER_X = 0.34f;

constexpr float INNER_X = 0.005f;

constexpr float INNER_Y = -0.11f;

constexpr float INNER_Z = 0.004f;

constexpr float OUTER_Z = -0.0f;
}

void ZiererForce700TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const third = context->at_piece_start;
    auto const fourth = context->at_piece_end;
    auto const end_flag = fourth && !context->open_end;
    auto const start_flag = third && !context->open_start;
    auto const odd_step = !(third || fourth) && (context->step_index & 1) != 0;
    if (odd_step) {
        if (context->current_slot != 1) {
            return;
        }
        auto const inverse = context->inverted_frame();
        if ((context->step_index & 3) == 1) {
            context->add_zierer_force_beam(inverse, context->start_frame, {.x = INNER_X, .y = INNER_Y, .z = INNER_Z}, context->end_frame,
                     {.x = OUTER_X, .y = 0.0f, .z = OUTER_Z});
            context->add_zierer_force_beam(inverse, context->start_frame, {.x = -INNER_X, .y = INNER_Y, .z = INNER_Z}, context->end_frame,
                     {.x = -OUTER_X, .y = 0.0f, .z = OUTER_Z});
            return;
        }
        context->add_zierer_force_beam(inverse, context->start_frame, {.x = OUTER_X, .y = 0.0f, .z = OUTER_Z}, context->end_frame,
                 {.x = INNER_X, .y = INNER_Y, .z = INNER_Z});
        context->add_zierer_force_beam(inverse, context->start_frame, {.x = -OUTER_X, .y = 0.0f, .z = OUTER_Z}, context->end_frame,
                 {.x = -INNER_X, .y = INNER_Y, .z = INNER_Z});
        return;
    }
    if (third) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = start_flag;
        engine::FilePath const path("fc700/tie_start_best.lwo");
        place_model(context, &path, &parameters);
    } else if (fourth) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = end_flag;
        engine::FilePath const path("fc700/tie_end_best.lwo");
        place_model(context, &path, &parameters);
    } else {
        ModelPlacementParameters const parameters;
        engine::FilePath const path("fc700/tie_best.lwo");
        place_model(context, &path, &parameters);
    }
    if (context->current_slot != 1) {
        return;
    }
    if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = context->inverted_frame();
        context->add_zierer_force_beam_pair(inverse, context->first_range_frame, {.x = OUTER_X, .y = 0.0f, .z = OUTER_Z}, {.x = -OUTER_X, .y = 0.0f, .z = OUTER_Z},
                      context->frame, {.x = INNER_X, .y = INNER_Y, .z = 0.0f}, {.x = -INNER_X, .y = INNER_Y, .z = 0.0f});
    }
    if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = context->inverted_frame();
        context->add_zierer_force_beam_pair(inverse, context->frame, {.x = INNER_X, .y = INNER_Y, .z = 0.0f}, {.x = -INNER_X, .y = INNER_Y, .z = 0.0f},
                      context->second_range_frame, {.x = OUTER_X, .y = 0.0f, .z = OUTER_Z}, {.x = -OUTER_X, .y = 0.0f, .z = OUTER_Z});
    }
}

namespace {
constexpr engine::Vector2<float> FORCE_EDIT_POINT = {.x = 0.0f, .y = -0.11f};

constexpr CrossTieFlag force_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::level_zero_color_map;

constexpr CrossTieFlag force_launch_cross_tie_flags =
    CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::step_count_one_modulo_four | CrossTieFlag::level_zero_color_map;
}

void ZiererForce700TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    auto const cross_tie_flags = mapped_slot(segment) == 1 ? force_launch_cross_tie_flags : force_cross_tie_flags;
    build_tube_segment_meshes(job_state, table, segment, context, piece_length, piece_start, piece_end, 0.0538f,
                              no_center_tube, cross_tie_flags,
                              [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)) * 0.5; });
}

engine::Vector2<float> const*ZiererForce700TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return index > 1 ? nullptr : &rail_points[index];
}

void ZiererForce700TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    auto const middle = FORCE_EDIT_POINT;
    stack->add_line(&rail_points[0], &middle);
    stack->add_line(&middle, &rail_points[1]);
}

std::int32_t ZiererForce700TrackStyle::plain_track_slot(Segment const*, std::int32_t requested) const {
    return requested > 0 ? 1 : 0;
}

void ZiererForce700TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "zierer_force", FIRST_BRAKE_TYPE_NAME);
}

void ZiererForce700TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "zierer_force", SECOND_BRAKE_TYPE_NAME);
}

void ZiererForce700TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "zierer_force", FIRST_TRANSPORT_TYPE_NAME);
}

ZiererForce700TrackStyle::ZiererForce700TrackStyle() : TrackStyle(TrackStyleId::zierer_force_700, 0.7) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/zierer_700_force_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.35f, .y = 0.0f};
    rail_points[1] = {.x = -0.35f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.4f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::zierer_fc700_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.7f;
    spine_type = core.set_spine_type(1, "2 Pipe with Diagonal Ties");
    spine_type->kind = RailConnectorPlacementType::zierer_fc700_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.7f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zierer_fc700_two_tube, 1.4, 0.4, 0.0);
}
}
