#include "nolimits/wooden_track_style.hpp"

#include "engine/base_object.hpp"
#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*WoodenTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 3);
}

namespace {
struct WoodenTrackStyleCrossTieUserObj : engine::BaseObject {
    WoodenProfileKind profile_kind = WoodenProfileKind::standard;
};

constexpr float WOODEN_LAUNCH_HARDWARE_DEPTH = -0.12f;

constexpr CrossTieFlag wooden_launch_cross_tie_flags =
    CrossTieFlag::ties_at_ends | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;

constexpr CrossTieFlag wooden_standard_cross_tie_flags = CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture | CrossTieFlag::skews_end_steps;
}

WoodenTrackStyle::WoodenTrackStyle(TrackStyleId track_style_id)
    : TrackStyle(track_style_id, track_style_id == TrackStyleId::wooden_timberliner ? 1.10998 : 1.0922) {
    auto const track_width = core.track_width;
    auto steel_supports_without_paint = false;
    if (track_style_id == TrackStyleId::wooden_rmc || track_style_id == TrackStyleId::wooden_rmc_launch) {
        load_style_file(engine::FilePath("rmc/trackstyle.xml"));
        core.no_paint_metal = true;
        core.no_paint_name.text.assign("No Paint on Steel Supports");
        steel_supports_without_paint = true;
    } else if (track_style_id == TrackStyleId::wooden_gci) {
        load_style_file(engine::FilePath("gci_mf/trackstyle.xml"));
    } else if (track_style_id == TrackStyleId::wooden_timberliner) {
        load_style_file(engine::FilePath("tgg_timberliner/trackstyle.xml"));
    } else {
        load_style_file(engine::FilePath("ptc/trackstyle.xml"));
    }
    auto const half_width = static_cast<float>(track_width * 0.5);
    rail_points[0] = {.x = -half_width, .y = 0.038f};
    rail_points[1] = {.x = -0.4191f, .y = -0.245f};
    rail_points[2] = {.x = 0.4191f, .y = -0.245f};
    rail_points[3] = {.x = half_width, .y = 0.038f};
    rail_points[4] = {.x = -0.6985f, .y = 0.038f};
    rail_points[5] = {.x = -0.4191f, .y = 0.038f};
    rail_points[6] = {.x = 0.4191f, .y = 0.038f};
    rail_points[7] = {.x = 0.6985f, .y = 0.038f};
    core.wooden_track = true;
    core.reset_spine_types();
    auto* const spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 0.6096f;
    if (steel_supports_without_paint) {
        spine_type->kind = RailConnectorPlacementType::ironhorse_tie_connector;
    }
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::single_node, 1.0, 0.0, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::ironhorse_tie_connector, 1.5, 0.27, 0.0);
}

engine::Vector3<double> WoodenTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = -0.6, .z = 0};
}

void WoodenTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    stack->add_line(&rail_points[4], &rail_points[5]);
    stack->add_line(&rail_points[5], &rail_points[1]);
    stack->add_line(&rail_points[1], &rail_points[2]);
    stack->add_line(&rail_points[2], &rail_points[6]);
    stack->add_line(&rail_points[6], &rail_points[7]);
}

void WoodenTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (style_id == TrackStyleId::wooden_rmc) {
        info->lists.add_wooden_hardware("rmc_std_hardware/rmc_std_frictionbrake", 0.0f);
        apply_brake_consts(info, "ironhorse", FIRST_BRAKE_TYPE_NAME);
        return;
    }
    if (style_id == TrackStyleId::wooden_rmc_launch) {
        info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_frictionbrake", -0.11f);
        apply_brake_consts(info, "ironhorselaunch", FIRST_BRAKE_TYPE_NAME);
        return;
    }
    info->lists.add_module("base:data/coasterstyles/misc/woody_brake");
    apply_brake_consts(info, "wooden", FIRST_BRAKE_TYPE_NAME);
}

void WoodenTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (style_id == TrackStyleId::wooden_rmc) {
        info->lists.add_wooden_hardware("rmc_std_hardware/rmc_std_magbrake", 0.0f);
        apply_brake_consts(info, "ironhorse", SECOND_BRAKE_TYPE_NAME);
        return;
    }
    if (style_id == TrackStyleId::wooden_rmc_launch) {
        info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_magbrake", WOODEN_LAUNCH_HARDWARE_DEPTH);
        apply_brake_consts(info, "ironhorselaunch", SECOND_BRAKE_TYPE_NAME);
        return;
    }
    apply_brake_consts(info, "wooden", SECOND_BRAKE_TYPE_NAME);
}

void WoodenTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    if (style_id == TrackStyleId::wooden_rmc) {
        info->lists.add_wooden_hardware("rmc_std_hardware/rmc_std_frictiontires", 0.0f);
        apply_transport_consts(info, "ironhorse", FIRST_TRANSPORT_TYPE_NAME);
        return;
    }
    if (style_id != TrackStyleId::wooden_rmc_launch) {
        apply_transport_consts(info, "wooden", FIRST_TRANSPORT_TYPE_NAME);
        return;
    }
    auto const& settings = *request->section_settings;
    if (settings.type == SectionType::lift && settings.lift_type == LiftType::friction_tire) {
        info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_translim", WOODEN_LAUNCH_HARDWARE_DEPTH);
        apply_transport_consts(info, "ironhorselaunch", SECOND_LAUNCH_TRANSPORT_TYPE_NAME);
        return;
    }
    info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_frictiontires", -0.052f);
    apply_transport_consts(info, "ironhorselaunch", FIRST_LAUNCH_TRANSPORT_TYPE_NAME);
}

void WoodenTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    if (style_id == TrackStyleId::wooden_rmc) {
        info->lists.add_wooden_hardware("rmc_std_hardware/rmc_std_lim", 0.0f);
        apply_transport_consts(info, "ironhorse", SECOND_TRANSPORT_TYPE_NAME);
        return;
    }
    if (style_id != TrackStyleId::wooden_rmc_launch) {
        apply_transport_consts(info, "wooden", SECOND_TRANSPORT_TYPE_NAME);
        return;
    }
    auto const& settings = *request->section_settings;
    auto const launch_hardware = [&settings] {
        switch (settings.type) {
        case SectionType::station:
            return settings.transport_enabled && settings.brake_opened_by_transport;
        case SectionType::lift:
            return settings.lift_type == LiftType::friction_tire;
        case SectionType::transport:
            return settings.brake_opened_by_transport;
        default:
            return false;
        }
    }();
    if (launch_hardware) {
        info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_translim", 0.0f);
        apply_transport_consts(info, "ironhorselaunch", "transportb2");
        return;
    }
    info->lists.add_wooden_hardware("rmc_launch_hardware/rmc_launch_brakelim", WOODEN_LAUNCH_HARDWARE_DEPTH);
    apply_transport_consts(info, "ironhorselaunch", "transportb1");
}

void WoodenTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                              TrackSegmentBuildContext* context, double piece_length, double piece_start, double piece_end,
                                              double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto shared_connection_matches = false;
    auto cross_ties = true;
    if (track->special_track() != nullptr) {
        auto const* const switch_track = track->special_track()->as_switch_track();
        if (switch_track != nullptr) {
            shared_connection_matches = switch_track->shared_connection_index == track->branch_index();
            cross_ties = shared_connection_matches;
        }
    }
    auto const rmc_style = style_id == TrackStyleId::wooden_rmc || style_id == TrackStyleId::wooden_rmc_launch;
    auto profile_kind = WoodenProfileKind::standard;
    if (style_id == TrackStyleId::wooden_timberliner) {
        profile_kind = WoodenProfileKind::timberliner;
    } else if (rmc_style) {
        profile_kind = WoodenProfileKind::rmc;
    }
    lod_set.set().add_profile_lods(job_state, table, track, context, true, profile_kind, piece_length, piece_start, piece_end);
    lod_set.set().add_profile_lods(job_state, table, track, context, false, profile_kind, piece_length, piece_start, piece_end);
    if (cross_ties) {
        auto const base_flags = rmc_style ? wooden_launch_cross_tie_flags : wooden_standard_cross_tie_flags;
        auto flags = shared_connection_matches ? base_flags | CrossTieFlag::single_step : base_flags;
        auto const margin = shared_connection_matches || rmc_style ? 0.0 : 0.3048;
        auto const scale = segment->tie_spacing_factor();
        WoodenTrackStyleCrossTieUserObj options;
        options.profile_kind = profile_kind;
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &flags, &options, piece_length, piece_start, piece_end,
                                       (rmc_style ? 1.2192 : 0.6096) * scale, margin);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void WoodenTrackStyle::build_transformed(TrackMeshContext const* context) const {
    if (static_cast<WoodenTrackStyleCrossTieUserObj const*>(context->options)->profile_kind == WoodenProfileKind::rmc) {
        place_rmc_ties(context);
        return;
    }
    place_chain_lift_mount(context);
}
}
