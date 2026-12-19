#include "nolimits/vekoma_minetrain_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/version_number.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr VersionNumber MINETRAIN_SLOT_VERSION{.major_version = 2, .minor_version = 6, .revision = 6, .build = 8};

constexpr double BEAM_LATERAL_OFFSET = 0.45;

constexpr double BEAM_EXTENT_GROWTH = 0.005f;

constexpr double OUTER_EXTENT_SHRINK = -0.2f;

constexpr CrossTieFlag cross_tie_base_flags = CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::skews_end_steps;
}

engine::Vector2<float> const*VekomaMinetrainTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    if (index > 2) {
        return nullptr;
    }
    return &rail_points[index];
}

engine::Vector3<double> VekomaMinetrainTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = -0.5, .z = 0};
}

std::int32_t VekomaMinetrainTrackStyle::step_count_override(std::int32_t, std::uint32_t, std::uint32_t,
                                                              TrackAttachmentMatch const* second_source, TrackAttachmentMatch const* first_source,
                                                              double distance, double length) const {
    auto const ratio = static_cast<float>(distance / length);
    auto const rounding = !(ratio >= 0.0f) ? -0.49999988f : 0.5f;
    auto const rounded = static_cast<std::int32_t>(rounding + ratio);
    auto value = rounded + 1;
    auto const has_second_attachment = second_source->type != TrackAttachmentType::none;
    auto const has_first_attachment = first_source->type != TrackAttachmentType::none;
    if (has_second_attachment && has_first_attachment) {
        return value > 1 ? value : 1;
    }
    if (has_second_attachment || has_first_attachment) {
        value = (value & 1) == 0 ? value : rounded;
        return value > 2 ? value : 2;
    }
    if ((value & 1) == 0) {
        value = rounded;
        if (ratio > static_cast<float>(rounded)) {
            value = rounded + 2;
        }
    }
    return value > 3 ? value : 3;
}

std::int32_t VekomaMinetrainTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    if (core.enabled_spine_type(static_cast<std::uint32_t>(requested)) == nullptr) {
        requested = 0;
    }
    auto const* const coaster = segment->coaster;
    if (coaster == nullptr || coaster->park == nullptr) {
        return requested;
    }
    if (MINETRAIN_SLOT_VERSION.is_newer_than(coaster->park->info_version)) {
        return requested;
    }
    auto const* const section = segment->section;
    if (!section->has_friction_tires() && !section->is_chain_lift()) {
        return requested;
    }
    if (requested == 0) {
        return 2;
    }
    return requested == 1 ? 3 : requested;
}

void VekomaMinetrainTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    engine::FilePath const path("base:data/coasterstyles/misc/corkscrew_brake");
    auto& entry = info->lists.add_module(path);
    entry.transform = engine::Matrix4x3rm<float>::identity();
    entry.transform.rows[1][3] = 0.14f;
    apply_brake_consts(info, "vek_mine", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMinetrainTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_mine", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMinetrainTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "vek_mine", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMinetrainTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "vek_mine", SECOND_TRANSPORT_TYPE_NAME);
}

void VekomaMinetrainTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const current_slot = context->current_slot;
    auto const previous_pair = context->previous_slot & ~1;
    auto const current_pair = context->current_slot & ~1;
    auto const next_pair = context->next_slot & ~1;
    auto const add_rail = [&](TubeFlag flags_value, double side) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.06f,
                                    static_cast<float>(core.track_width * side), 0.0f, 0.0, 0.0);
    };
    add_rail(TubeFlag::mirrored_rail, -0.5);
    add_rail(TubeFlag::rail, 0.5);
    if (current_pair == 2) {
        TrackSegmentBuildContext copy(*context);
        copy.end_extents.first_lateral = copy.end_extents.first_lateral + BEAM_EXTENT_GROWTH;
        copy.end_extents.second_lateral = copy.end_extents.second_lateral + BEAM_EXTENT_GROWTH;
        auto const add_beams = [&](bool mirrored, double lateral_offset) {
            BoxSpineSettings settings{.start_cap = previous_pair != 2, .end_cap = next_pair != 2};
            lod_set.set().add_beam_box_spine_lods(job_state, table, track, &copy, &settings,
                                                  mirrored ? BeamSpineShape::mirrored_c_beam : BeamSpineShape::c_beam, piece_length, piece_start,
                                                  piece_end, 0.0, 0.1, 0x1.1eb852p-2, 0.01, lateral_offset, -0.51);
        };
        add_beams(false, BEAM_LATERAL_OFFSET);
        add_beams(true, -BEAM_LATERAL_OFFSET);
    } else {
        TrackSegmentBuildContext copy(*context);
        auto flags = TubeFlag::spine;
        if (previous_pair == 2) {
            copy.end_extents.first_lateral = copy.end_extents.first_lateral + OUTER_EXTENT_SHRINK;
            flags |= TubeFlag::start_cap;
        }
        if (next_pair == 2) {
            copy.end_extents.second_lateral = copy.end_extents.second_lateral + OUTER_EXTENT_SHRINK;
            flags |= TubeFlag::end_cap;
        }
        lod_set.set().add_tube_lods(job_state, table, track, &copy, &flags, piece_length, piece_start, piece_end, 0.17f, 0.0f,
                                    -0.51f, 0.0, 0.0);
    }
    auto const weight = spine_weight(segment);
    VekomaMinetrainTrackStyle::TieUserObj options;
    options.places_cross_beams = false;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto const plain_slot = (current_slot & ~2) == 0;
    auto const tie_weight = plain_slot ? weight : weight * 0.5f;
    auto tie_model_pass_flags = cross_tie_base_flags | CrossTieFlag::level_one | CrossTieFlag::level_two;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &tie_model_pass_flags, &options, piece_length, piece_start, piece_end,
                                   static_cast<double>(tie_weight), 0.0);
    if (plain_slot) {
        options.places_tie_models = false;
        options.places_cross_beams = true;
        auto* const second_segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto cross_beam_pass_flags = cross_tie_base_flags;
        second_segment_object->add_cross_ties(job_state, table, track,
                                              const_cast<Segment*>(segment), context, &cross_beam_pass_flags, &options, piece_length, piece_start,
                                              piece_end, static_cast<double>(tie_weight), 0.0);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

VekomaMinetrainTrackStyle::VekomaMinetrainTrackStyle() : TrackStyle(TrackStyleId::vekoma_minetrain, 0.9) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("vek_minetrain/trackstyle.xml"));
    rail_points[0] = {.x = 0.45f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.51f};
    rail_points[2] = {.x = -0.45f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 0.75f;
    spine_type = core.set_spine_type(1, "No Planks");
    spine_type->weight = 1.5f;
    spine_type = core.set_spine_type(2, "C Beam");
    spine_type->weight = 0.75f;
    spine_type->minimum_version = {.major_version = 2, .minor_version = 6, .revision = 6, .build = 8};
    spine_type->kind = RailConnectorPlacementType::vekoma_minetrain_cbeam_connector;
    spine_type = core.set_spine_type(3, "C Beam (No Planks)");
    spine_type->weight = 1.5f;
    spine_type->minimum_version = {.major_version = 2, .minor_version = 6, .revision = 6, .build = 8};
    spine_type->kind = RailConnectorPlacementType::vekoma_minetrain_cbeam_connector;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::vekoma_minetrain_cbeam_connector, 0.0, 0.0, 0.32);
}
}
