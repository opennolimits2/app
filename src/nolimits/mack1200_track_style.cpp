#include "nolimits/mack1200_track_style.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const* Mack1200TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

engine::Vector3<double> Mack1200TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.85f);
}

void Mack1200TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, true);
}

char const* Mack1200TrackStyle::consts_name() const {
    if (style_id == TrackStyleId::mack_stryker) {
        return "mack_stryker";
    }
    if (style_id == TrackStyleId::mack_xtreme_spinner) {
        return "mack_xtreme_spinner";
    }
    return nullptr;
}

void Mack1200TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (auto const* const name = consts_name()) {
        apply_brake_consts(info, name, FIRST_BRAKE_TYPE_NAME);
    }
}

void Mack1200TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (auto const* const name = consts_name()) {
        apply_brake_consts(info, name, SECOND_BRAKE_TYPE_NAME);
    }
}

void Mack1200TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    if (auto const* const name = consts_name()) {
        apply_transport_consts(info, name, FIRST_TRANSPORT_TYPE_NAME);
    }
}

void Mack1200TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    if (auto const* const name = consts_name()) {
        apply_transport_consts(info, name, SECOND_TRANSPORT_TYPE_NAME);
    }
}

void Mack1200TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                              TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                              double piece_end, double) const {
    build_mack_segment_meshes(0.6f, 0.06985f, -0.85f, job_state, table, segment, context, piece_length, piece_start, piece_end);
}

void Mack1200TrackStyle::place_end_flange(TrackMeshContext const* context, bool last_step) const {
    auto const neighbour_slot = last_step ? context->previous_slot : context->next_slot;
    if ((context->current_slot | neighbour_slot) != 0) {
        return;
    }
    BoltFlangeParameters const flange{.start_angle = engine::radians(90.0f),
                                      .bolt_size = 0.0f,
                                      .diameter_override = 0.03f,
                                      .reversed = false,
                                      .adds_wedge_heads = false,
                                      .places_bolts = true,
                                      .skips_plate = false,
                                      .sinks_into_tube = false,
                                      .low_render_layer = false,
                                      .overrides_diameter = true};
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    if (last_step) {
        mutable_context->place_bolt_flange(0, context->output->main_material(), &flange, 0.0f, -0.85f, 0.0f, 0.18f, 0.07f);
        return;
    }
    mutable_context->place_nut_flange(0, context->output->main_material(), &flange, 0.0f, -0.85f, 0.0f, 0.18f, 0.07f);
}

void Mack1200TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    if (context->step_index == 0 && context->first_requested) {
        place_end_flange(context, false);
        return;
    }
    if (context->step_index + 1 == context->step_count && context->second_requested) {
        place_end_flange(context, true);
    }
}

Mack1200TrackStyle::Mack1200TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 1.2) {
    if (track_style_id == TrackStyleId::mack_stryker) {
        load_style_file(engine::FilePath("base:data/coasterstyles/mack_stryker_track/mack_stryker_trackstyle.xml"));
    } else if (track_style_id == TrackStyleId::mack_xtreme_spinner) {
        load_style_file(engine::FilePath("base:data/coasterstyles/mack_xtreme_spinner_track/trackstyle.xml"));
    } else {
        ASSERT(false);
    }
    rail_points[0] = {.x = -0.6f, .y = 0.0f};
    rail_points[1] = {.x = 0.6f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.85f};
    core.cross_tie_open_end_margin = 0.0010000000474974513;
    core.reset_spine_types();
    auto* const spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::mack_launch_tie_support_b;
    spine_type->weight = 1.04f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::mack_launch_tie_support_b, 2.0799999237060547, 0.2, 0.0);
}
}
