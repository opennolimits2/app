#include "nolimits/gerstlauer1200_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr BoxBeamOption box_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;

constexpr BoxBeamOption box_options_level_one = BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;

constexpr BoxBeamOption box_options_other_levels = BoxBeamOption::noisy_texture;
}

void Gerstlauer1200TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const level = context->level;
    auto const level_zero = level == TrackMeshLevel::highest;
    auto const box_options = level_zero ? box_options_level_zero : (level == TrackMeshLevel::high ? box_options_level_one : box_options_other_levels);
    auto const range_start = context->at_piece_start;
    auto const range_end = context->at_piece_end;
    auto const value = static_cast<std::uint32_t>(context->previous_slot);
    auto const first_slot = static_cast<std::uint32_t>(context->current_slot);
    auto const second_slot = static_cast<std::uint32_t>(context->next_slot);
    if (first_slot <= 1) {
        if (range_start) {
            place_default_model(context, level_zero ? "tie1200_start_best.lwo" : "tie1200_start_norm.lwo");
            if (value <= 2) {
                mutable_context->place_gerstlauer_1200_corner_bolts(true);
            }
        } else if (range_end) {
            place_default_model(context, level_zero ? "tie1200_end_best.lwo" : "tie1200_end_norm.lwo");
            if (second_slot <= 2) {
                mutable_context->place_gerstlauer_1200_corner_bolts(false);
            }
        } else {
            place_default_model(context, level_zero ? "tie1200_best.lwo" : "tie1200_norm.lwo");
        }
        if (context->current_slot == 1) {
            context->add_gerstlauer_1200_frame_beams(&box_options, false, style_id);
        }
        return;
    }
    auto const style_id = this->style_id;
    if (range_start) {
        place_default_model(context, level_zero ? "gerst_1200_3tube_start_best.lwo" : "gerst_1200_3tube_start_norm.lwo");
        if (value <= 2) {
            mutable_context->place_gerstlauer_1200_corner_bolts(true);
            if (value == 2) {
                mutable_context->place_gerstlauer_1200_extra_bolts(true);
            }
        }
    } else if (range_end) {
        place_default_model(context, level_zero ? "gerst_1200_3tube_end_best.lwo" : "gerst_1200_3tube_end_norm.lwo");
        if (second_slot <= 2) {
            mutable_context->place_gerstlauer_1200_corner_bolts(false);
            if (second_slot == 2) {
                mutable_context->place_gerstlauer_1200_extra_bolts(false);
            }
        }
    } else {
        place_default_model(context, level_zero ? "gerst_1200_3tube_best.lwo" : "gerst_1200_3tube_norm.lwo");
    }
    context->add_gerstlauer_1200_frame_beams(&box_options, true, style_id);
}

namespace {
constexpr double WIDE_1200_CENTER_OFFSET = -0.725;
}

engine::Vector3<double> Gerstlauer1200TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    if (mapped_slot(segment) == 2) {
        return {.x = 0, .y = WIDE_1200_CENTER_OFFSET, .z = 0};
    }
    auto const mapped = mapped_slot(segment);
    return {.x = 0, .y = 5 <= mapped && mapped <= 6 ? WIDE_1200_CENTER_OFFSET : -0.1, .z = 0};
}

void Gerstlauer1200TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    auto const closed = static_cast<std::uint32_t>(slot) < 7 && ((0x64u >> slot) & 1) != 0;
    add_rail_lines(stack, slot, closed);
}

std::int32_t Gerstlauer1200TrackStyle::step_count_override(std::int32_t kind, std::uint32_t first, std::uint32_t second,
                                                             TrackAttachmentMatch const* second_source, TrackAttachmentMatch const* first_source,
                                                             double distance, double length) const {
    if (static_cast<std::uint32_t>(kind - 3) > 3) {
        return -1;
    }
    auto const ratio = static_cast<float>(distance / length);
    auto const rounding = !(ratio >= 0.0f) ? -0.49999988f : 0.5f;
    auto const rounded = static_cast<std::int32_t>(rounding + ratio);
    auto choice = false;
    if (first != 0) {
        choice = first_source->type != TrackAttachmentType::none;
        if (!choice && second != 0) {
            choice = second_source->type != TrackAttachmentType::none;
        }
    } else if (second != 0) {
        choice = second_source->type != TrackAttachmentType::none;
    }
    auto value = rounded + 1;
    if ((value & 1) == 0 && !choice) {
        value = rounded;
        if (!(ratio < static_cast<float>(rounded))) {
            value = rounded + 2;
        }
    }
    auto const lower = value > 0 ? value : 0;
    auto const upper = static_cast<std::uint32_t>(lower) > 2 ? lower : 2;
    return (first & second) != 0 ? upper : lower;
}

std::int32_t Gerstlauer1200TrackStyle::plain_track_slot(Segment const*, std::int32_t requested) const {
    return static_cast<std::uint32_t>(requested) < 7 ? requested : 0;
}

void Gerstlauer1200TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("95dropfrictionbrake");
    apply_brake_consts(info, "gerst_1200", FIRST_BRAKE_TYPE_NAME);
}

void Gerstlauer1200TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("95dropmagbrake");
    apply_brake_consts(info, "gerst_1200", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer1200TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("95dropfrictiontire");
    entry.lift_identity(0.05f);
    apply_transport_consts(info, "gerst_1200", FIRST_TRANSPORT_TYPE_NAME);
}

void Gerstlauer1200TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("95dropmagbrake");
    apply_transport_consts(info, "gerst_1200", SECOND_TRANSPORT_TYPE_NAME);
}

Gerstlauer1200TrackStyle::Gerstlauer1200TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 1.2) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(track_style_id == TrackStyleId::gerstlauer_1200_infinity
                        ? engine::FilePath("trackstyles/gerst_1200inf_trackstyle.xml")
                        : engine::FilePath("trackstyles/gerst_1200_trackstyle.xml"));
    rail_points[0] = {.x = 0.6f, .y = 0.0f};
    rail_points[1] = {.x = -0.6f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.73f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_1200_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.75f;
    spine_type = core.set_spine_type(1, "2 Pipe with diagonal ties");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_1200_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.75f;
    spine_type = core.set_spine_type(2, "3 Pipe");
    spine_type->allows_support_cross_ties = false;
    spine_type->kind = RailConnectorPlacementType::gerstlauer_1200_three_tube;
    spine_type->weight = 0.72f;
    spine_type = core.set_spine_type(3, "Modern 2 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_modern_two_tube_bevel;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(4, "Modern 2 Pipe with diagonal ties");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_modern_two_tube_bevel;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(5, "Modern 3 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_modern_three_tube_bevel;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(6, "Modern 3 Pipe with diagonal ties");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_modern_three_tube_bevel;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 1.0f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_1200_two_tube, 1.5, 0.22, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_1200_three_tube, 1.44, 0.16, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_modern_two_tube_bevel, 0.3, 0.22, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_modern_three_tube_bevel, 0.3, 0.16, 0.0);
}
}
