#include "nolimits/zierer_esc900_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/zierer_tie_beams.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr float FLANGE_Y = -0.779f;

constexpr float FLANGE_RADIUS = 0.13f;

constexpr float FLANGE_INNER_RADIUS = 0.081f;

constexpr std::int32_t FLANGE_BOLT_COUNT = 5;

constexpr float NARROW_MIDDLE_BEAM_SIZE = 0.08f;
}

BoltFlangeParameters ZiererESC900TrackStyle::flange_parameters(bool places_bolts) {
    return {.start_angle = 0.0f,
            .bolt_size = 0.0f,
            .diameter_override = 0.1f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = places_bolts,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = false};
}

void ZiererESC900TrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const third = context->at_piece_start;
    auto const fourth = context->at_piece_end;
    auto const start_flag = third && !context->open_start;
    auto const end_flag = fourth && !context->open_end;
    auto const odd_step = !(third || fourth) && (context->step_index & 1) != 0;
    auto const current_slot = context->current_slot;
    auto const options = zierer_tie_options(context->level);
    if (static_cast<std::uint32_t>(current_slot) > 2) {
        return;
    }
    if (current_slot == 2) {
        auto const bolts_on_end = end_flag && context->next_slot == 2;
        auto const nuts_on_start = start_flag && context->previous_slot == 2;
        if (third) {
            auto const parameters = flange_parameters(start_flag);
            place_zierer_tie_model(context, start_flag, "esc900/tie900_3tube_start_best.lwo", "esc900/tie900_3tube_start_norm.lwo");
            context->add_zierer_escape_wide_end_beams(options);
            if (nuts_on_start) {
                auto* const material = context->output->main_material();
                context->place_nut_flange(FLANGE_BOLT_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
        } else if (fourth) {
            auto const parameters = flange_parameters(end_flag);
            place_zierer_tie_model(context, end_flag, "esc900/tie900_3tube_end_best.lwo", "esc900/tie900_3tube_end_norm.lwo");
            context->add_zierer_escape_wide_end_beams(options);
            if (bolts_on_end) {
                auto* const material = context->output->main_material();
                context->place_bolt_flange(FLANGE_BOLT_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
        } else if (odd_step) {
            context->add_zierer_escape_wide_odd_step(options);
            return;
        } else {
            context->add_zierer_escape_wide_middle_beams(options);
        }
        context->add_zierer_escape_caps(options);
        return;
    }
    if (current_slot == 1) {
        if (odd_step) {
            context->add_zierer_escape_narrow_odd_step();
            return;
        }
        context->add_zierer_escape_narrow_range_steps();
    }
    if (odd_step) {
        return;
    }
    if (third) {
        place_zierer_tie_model(context, start_flag, "esc900/tie900_start_best.lwo", "esc900/tie900_start_norm.lwo");
        return;
    }
    if (fourth) {
        place_zierer_tie_model(context, end_flag, "esc900/tie900_end_best.lwo", "esc900/tie900_end_norm.lwo");
        return;
    }
    context->add_zierer_box(options, frame_point(0.45f, 0.0f, 0.0f), frame_point(-0.45f, 0.0f, 0.0f), NARROW_MIDDLE_BEAM_SIZE,
                   NARROW_MIDDLE_BEAM_SIZE);
}

void ZiererESC900TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot == 2);
}

void ZiererESC900TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/zierer/esc_hardware/esc_frictionbrake"));
    apply_brake_consts(info, "zierer_esc", FIRST_BRAKE_TYPE_NAME);
}

void ZiererESC900TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/zierer/esc_hardware/esc_fixed_mag"));
    apply_brake_consts(info, "zierer_esc", SECOND_BRAKE_TYPE_NAME);
}

void ZiererESC900TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/zierer/esc_hardware/esc_tire"));
    apply_transport_consts(info, "zierer_esc", FIRST_TRANSPORT_TYPE_NAME);
}

void ZiererESC900TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/zierer/esc_hardware/esc_fixed_mag"));
    apply_transport_consts(info, "zierer_esc", SECOND_TRANSPORT_TYPE_NAME);
}

ZiererESC900TrackStyle::ZiererESC900TrackStyle() : TrackStyle(TrackStyleId::zierer_esc_900, 0.896) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/zierer_900_esc_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.448f, .y = 0.0f};
    rail_points[1] = {.x = -0.448f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.779f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::zierer_esc900_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(1, "2 Pipe with diagonal ties");
    spine_type->kind = RailConnectorPlacementType::zierer_esc900_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(2, "3 Pipe");
    spine_type->kind = RailConnectorPlacementType::zierer_tube_box_connector;
    spine_type->weight = 0.9f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zierer_esc900_two_tube, 1.8, 0.36, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zierer_tube_box_connector, 1.8, 0.41, 0.0);
}
}
