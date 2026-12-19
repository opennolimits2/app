#include "nolimits/arrow_suspended_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/arrow_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr float SUSPENDED_TUBE_RADIUS = 0.05715f;

constexpr float SUSPENDED_FLANGE_RADIUS = 0.23f;

constexpr float SUSPENDED_FLANGE_INNER_RADIUS = 0.161925f;

constexpr std::int32_t SUSPENDED_FLANGE_COUNT = 12;

constexpr CrossTieFlag suspended_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ties_at_ends | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

engine::Vector2<float> const*ArrowSuspendedTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    if (index > 2) {
        return nullptr;
    }
    return &rail_points[index];
}

engine::Vector3<double> ArrowSuspendedTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = 0.5, .z = 0};
}

void ArrowSuspendedTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto rail_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &rail_flags, piece_length, piece_start, piece_end, SUSPENDED_TUBE_RADIUS,
                                static_cast<float>(core.track_width * -0.5), 0.0f, 0.0, 0.0);
    auto mirrored_rail_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &mirrored_rail_flags, piece_length, piece_start, piece_end, SUSPENDED_TUBE_RADIUS,
                                static_cast<float>(core.track_width * 0.5), 0.0f, 0.0, 0.0);
    auto spine_flags = TubeFlag::spine;
    lod_set.set().add_tube_lods(job_state, table, track, context, &spine_flags, piece_length, piece_start, piece_end,
                                0.161925f, 0.0f, static_cast<float>(lim_extent), 0.0, 0.0);
    auto const weight = spine_weight(segment);
    auto cross_tie_flags = suspended_cross_tie_flags;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void ArrowSuspendedTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    if (context->at_piece_start) {
        if (context->open_start) {
            return;
        }
        auto const extent = static_cast<float>(lim_extent);
        auto* const material = context->output->main_material();
        auto const parameters = arrow_flange_parameters();
        mutable_context->place_nut_flange(SUSPENDED_FLANGE_COUNT, material, &parameters, 0.0f, extent, 0.0f, SUSPENDED_FLANGE_RADIUS,
                                          SUSPENDED_FLANGE_INNER_RADIUS);
        return;
    }
    if (context->at_piece_end) {
        if (context->open_end) {
            return;
        }
        auto const extent = static_cast<float>(lim_extent);
        auto* const material = context->output->main_material();
        auto const parameters = arrow_flange_parameters();
        mutable_context->place_bolt_flange(SUSPENDED_FLANGE_COUNT, material, &parameters, 0.0f, extent, 0.0f, SUSPENDED_FLANGE_RADIUS,
                                           SUSPENDED_FLANGE_INNER_RADIUS);
        return;
    }
    if (context->level != TrackMeshLevel::highest) {
        engine::FilePath const path("suspended_tie_good.3DS");
        ModelPlacementParameters const parameters;
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("suspended_tie_best.3DS");
    ModelPlacementParameters const parameters;
    place_model(context, &path, &parameters);
}

void ArrowSuspendedTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("suspended_brake");
    apply_brake_consts(info, "arrow_suspended", FIRST_BRAKE_TYPE_NAME);
}

void ArrowSuspendedTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("suspended_LIM");
    apply_brake_consts(info, "arrow_suspended", SECOND_BRAKE_TYPE_NAME);
}

void ArrowSuspendedTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("suspended_tires_new");
    apply_transport_consts(info, "arrow_suspended", FIRST_TRANSPORT_TYPE_NAME);
}

void ArrowSuspendedTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("suspended_LIM");
    apply_transport_consts(info, "arrow_suspended", SECOND_TRANSPORT_TYPE_NAME);
}

ArrowSuspendedTrackStyle::ArrowSuspendedTrackStyle() : TrackStyle(TrackStyleId::arrow_suspended, 0.6095999999999999) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("suspended/trackstyle.xml"));
    core.cross_tie_run_step = 0.005;
    lim_extent = 0x1.521ff2ap-2;
    rail_points[0] = {.x = static_cast<float>((core.track_width * -0.5)), .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = 0.3302f};
    rail_points[2] = {.x = static_cast<float>((core.track_width * 0.5)), .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 1.0f;
}
}
