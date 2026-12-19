#include "nolimits/maurer_x_car_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_devices.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*MaurerXCarTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

engine::Vector3<double> MaurerXCarTrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const* const section = segment->section;
    auto const tires = section->has_friction_tires();
    auto const brakes = section->has_friction_brakes();
    return constant_center_offset(tires || brakes ? -0.75 : -0.5);
}

void MaurerXCarTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xcar_brake"));
    apply_brake_consts(info, "maurer_xcar", FIRST_BRAKE_TYPE_NAME);
}

void MaurerXCarTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xcar_lim"));
    apply_brake_consts(info, "maurer_xcar", SECOND_BRAKE_TYPE_NAME);
}

void MaurerXCarTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xcar_tires"));
    apply_transport_consts(info, "maurer_xcar", FIRST_TRANSPORT_TYPE_NAME);
}

void MaurerXCarTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xcar_lim"));
    apply_transport_consts(info, "maurer_xcar", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
constexpr float X_CAR_TUBE_RADIUS = 0.08f;

constexpr CrossTieFlag x_car_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ties_at_ends | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

void MaurerXCarTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                  TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                  double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const current_active = context->section_devices.has_friction_device();
    auto const current_clear = !current_active;
    auto const center_trim = current_active ? -0x1.333334p-2 : 0.0;
    auto const previous_active = context->previous_section_devices.has_friction_device();
    auto const next_active = context->next_section_devices.has_friction_device();
    auto const base_flags = previous_active || current_clear ? TubeFlag::spine : TubeFlag::spine | TubeFlag::offset_ramp_at_start;
    auto center_flags = next_active || current_clear ? base_flags : base_flags | TubeFlag::offset_ramp_at_end;
    auto rail_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &rail_flags, piece_length, piece_start, piece_end, X_CAR_TUBE_RADIUS,
                                static_cast<float>(core.track_width * -0.5), 0.0f, 0.0, 0.0);
    auto mirrored_rail_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &mirrored_rail_flags, piece_length, piece_start, piece_end, X_CAR_TUBE_RADIUS,
                                static_cast<float>(core.track_width * 0.5), 0.0f, 0.0, 0.0);
    lod_set.set().add_tube_lods(job_state, table, track, context, &center_flags, piece_length, piece_start, piece_end, 0.16f,
                                0.0f, -0.42f, center_trim, 0.65);
    auto const weight = spine_weight(segment);
    MaurerXCarCrossTieUserObj options;
    options.lowered_sections = with_flag(options.lowered_sections, XCarLoweredSection::previous, previous_active);
    options.lowered_sections = with_flag(options.lowered_sections, XCarLoweredSection::next, next_active);
    options.lowered_sections = with_flag(options.lowered_sections, XCarLoweredSection::current, current_active);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto cross_tie_flags = x_car_cross_tie_flags;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, &options, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

namespace {
constexpr std::int32_t X_CAR_FLANGE_COUNT = 10;

constexpr float X_CAR_FLANGE_RADIUS = 0.21f;

constexpr float X_CAR_FLANGE_INNER_RADIUS = 0.16f;

BoltFlangeParameters x_car_flange_parameters() {
    return {.start_angle = engine::radians(90.0f),
            .bolt_size = 0.0f,
            .diameter_override = 0.1f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = true,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = false};
}
}

void MaurerXCarTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const is_start = context->at_piece_start;
    auto const is_end = context->at_piece_end;
    auto const lowered_sections = static_cast<MaurerXCarCrossTieUserObj const*>(context->options)->lowered_sections;
    auto lowered = false;
    if (has_flag(lowered_sections, XCarLoweredSection::current)) {
        if (is_start && has_flag(lowered_sections, XCarLoweredSection::previous)) {
            lowered = true;
        } else {
            auto const matches = (is_end && has_flag(lowered_sections, XCarLoweredSection::next)) || (!is_start && !is_end);
            lowered = matches;
        }
    }
    auto const flange_depth = lowered ? -0.71999997f : -0.42f;
    if (is_start) {
        if (context->open_start || context->level == TrackMeshLevel::medium) {
            return;
        }
        auto const flange = x_car_flange_parameters();
        mutable_context->place_nut_flange(X_CAR_FLANGE_COUNT, context->output->main_material(), &flange, 0.0f, flange_depth, 0.0f,
                                          X_CAR_FLANGE_RADIUS, X_CAR_FLANGE_INNER_RADIUS);
        ModelPlacementParameters parameters;
        parameters.places_bolts = true;
        place_x_car_start_tie(context, "xcar_tie_start_best.lwo", "xcar_tie_start_good.lwo", parameters);
        return;
    }
    if (is_end) {
        if (context->open_end || context->level == TrackMeshLevel::medium) {
            return;
        }
        auto const flange = x_car_flange_parameters();
        mutable_context->place_bolt_flange(X_CAR_FLANGE_COUNT, context->output->main_material(), &flange, 0.0f, flange_depth, 0.0f,
                                           X_CAR_FLANGE_RADIUS, X_CAR_FLANGE_INNER_RADIUS);
        ModelPlacementParameters parameters;
        parameters.places_bolts = true;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
        place_x_car_start_tie(context, "xcar_tie_start_best.lwo", "xcar_tie_start_good.lwo", parameters);
        return;
    }
    ModelPlacementParameters const parameters;
    if (context->level == TrackMeshLevel::highest) {
        if (lowered) {
            place_path(context, "xcar_tie_best_lowered.lwo", parameters);
            return;
        }
        place_path(context, "xcar_tie_best.lwo", parameters);
        return;
    }
    if (context->level == TrackMeshLevel::high) {
        if (lowered) {
            place_path(context, "xcar_tie_good_lowered.lwo", parameters);
            return;
        }
        place_path(context, "xcar_tie_good.lwo", parameters);
        return;
    }
    if (lowered) {
        place_path(context, "xcar_tie_normal_lowered.lwo", parameters);
        return;
    }
    place_path(context, "xcar_tie_normal.lwo", parameters);
}

MaurerXCarTrackStyle::MaurerXCarTrackStyle() : TrackStyle(TrackStyleId::maurer_x_car, 1.0) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("maurer_xcar/trackstyle.xml"));
    rail_points[0] = {.x = 0.5f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.56f};
    rail_points[2] = {.x = -0.5f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 1.0f;
}
}
