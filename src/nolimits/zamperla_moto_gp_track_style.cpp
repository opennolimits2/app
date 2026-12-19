#include "nolimits/zamperla_moto_gp_track_style.hpp"

#include "engine/base_object.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr CrossTieFlag moto_gp_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::level_zero_color_map;
}

void ZamperlaMotoGPTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    build_tube_segment_meshes(job_state, table, segment, context, piece_length, piece_start, piece_end, 0.07f,
                                   no_center_tube, moto_gp_cross_tie_flags,
                                   [](Segment const* measured) { return measured->tie_spacing_factor() * 0x1.333334p-1 * 0.5; });
}

engine::Vector2<float> const*ZamperlaMotoGPTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 1);
}

engine::Vector3<double> ZamperlaMotoGPTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.09);
}

void ZamperlaMotoGPTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/zamperla_motogp/motogpfrictionbrake"));
    apply_brake_consts(info, "zamp_motogp", FIRST_BRAKE_TYPE_NAME);
}

void ZamperlaMotoGPTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "zamp_motogp", SECOND_BRAKE_TYPE_NAME);
}

void ZamperlaMotoGPTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "zamp_motogp", FIRST_TRANSPORT_TYPE_NAME);
}

void ZamperlaMotoGPTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& transform = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/15miscLIM")).transform;
    transform.rows = {{{1.0f, 0.0f, 0.0f, 0.245f}, {0.0f, 1.0f, 0.0f, 0.04f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    apply_transport_consts(info, "zamp_motogp", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
constexpr float MOTO_GP_REACH = 0.32f;

constexpr float MOTO_GP_CAP_DEPTH = -0.02f;

constexpr float MOTO_GP_CAP_DROP = -0.02f;

constexpr float MOTO_GP_CAP_RISE = 0.02f;
}

void ZamperlaMotoGPTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const is_start = context->at_piece_start;
    auto const is_end = context->at_piece_end;
    auto const odd_step = !is_start && !is_end && (context->step_index & 1) != 0;
    auto const kind = context->current_slot;
    if (odd_step) {
        if (kind != 1) {
            return;
        }
        auto inverse = context->frame;
        inverse.invert_rigid();
        context->place_moto_gp_beam(inverse, context->start_frame, {.x = -MOTO_GP_REACH, .y = 0.0f, .z = -0.01f}, context->end_frame,
                           {.x = MOTO_GP_REACH, .y = 0.0f, .z = 0.01f}, false);
    } else {
        ModelPlacementParameters parameters;
        if (is_start) {
            parameters.places_bolts = !context->open_start;
            place_path(context, "tie_900_start_best.lwo", parameters);
        } else if (is_end) {
            parameters.places_bolts = !context->open_end;
            place_path(context, "tie_900_end_best.lwo", parameters);
        } else {
            place_path(context, "tie_900_best.lwo", parameters);
        }
        if (kind != 1) {
            return;
        }
    }
    if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto inverse = context->frame;
        inverse.invert_rigid();
        context->place_moto_gp_beam(inverse, context->first_range_frame, {.x = -MOTO_GP_REACH, .y = MOTO_GP_CAP_DEPTH, .z = MOTO_GP_CAP_DROP},
                           context->frame, {.x = MOTO_GP_REACH, .y = MOTO_GP_CAP_DEPTH, .z = MOTO_GP_CAP_RISE}, true);
    }
    if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto inverse = context->frame;
        inverse.invert_rigid();
        context->place_moto_gp_beam(inverse, context->frame, {.x = -MOTO_GP_REACH, .y = MOTO_GP_CAP_DEPTH, .z = MOTO_GP_CAP_DROP},
                           context->second_range_frame, {.x = MOTO_GP_REACH, .y = MOTO_GP_CAP_DEPTH, .z = MOTO_GP_CAP_RISE}, true);
    }
}

ZamperlaMotoGPTrackStyle::ZamperlaMotoGPTrackStyle() : TrackStyle(TrackStyleId::zamperla_moto_gp, 0.9) {
    load_style_file(engine::FilePath("trackstyles/zamperla_motogp_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.45f, .y = 0.0f};
    rail_points[1] = {.x = -0.45f, .y = 0.0f};
    core.reset_spine_types();
    auto* spine_type = core.set_spine_type(1, "2 Pipe with Cross-beam");
    spine_type->kind = RailConnectorPlacementType::motogp_rail_connector;
    spine_type->weight = 0.6f;
    spine_type = core.set_spine_type(0, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::motogp_rail_connector;
    spine_type->weight = 0.6f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::motogp_rail_connector, 1.2f, 0.32, 0.0);
}
}
