#include "nolimits/zamperla_junior800_track_style.hpp"

#include "engine/base_object.hpp"
#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr CrossTieFlag junior_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::level_zero_color_map;
}

void ZamperlaJunior800TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                         TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                         double piece_end, double) const {
    auto const previous_flags = context->previous_slot == 0 ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
    auto const center_flags = context->next_slot == 0 ? previous_flags : previous_flags | TubeFlag::end_cap;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.061f,
        [center_flags, context]() -> std::optional<CenterTube> {
            if (context->current_slot != 0) {
                return std::nullopt;
            }
            return CenterTube{.radius = 0.125f, .third_scale = -0.3f, .flags = center_flags};
        },
        junior_cross_tie_flags, [](Segment const* measured) { return measured->tie_spacing_factor() * 0x1.666666p-1; });
}

engine::Vector3<double> ZamperlaJunior800TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    return constant_center_offset(mapped_slot(segment) == 0 ? -0.4 : -0.05);
}

std::int32_t ZamperlaJunior800TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const special = segment->has_special_track();
    auto const tires = segment->section->has_friction_tires();
    return (requested > 0) | (special | tires);
}

void ZamperlaJunior800TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamjr_brake"));
    apply_brake_consts(info, "zamp_junior", FIRST_BRAKE_TYPE_NAME);
}

void ZamperlaJunior800TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamjr_lim"));
    apply_brake_consts(info, "zamp_junior", SECOND_BRAKE_TYPE_NAME);
}

void ZamperlaJunior800TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamjr_tires"));
    apply_transport_consts(info, "zamp_junior", FIRST_TRANSPORT_TYPE_NAME);
}

void ZamperlaJunior800TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamjr_lim"));
    apply_transport_consts(info, "zamp_junior", SECOND_TRANSPORT_TYPE_NAME);
}

ZamperlaJunior800TrackStyle::ZamperlaJunior800TrackStyle() : TrackStyle(TrackStyleId::zamperla_junior_800, 0.8) {
    load_style_file(engine::FilePath("trackstyles/zamperla_junior800_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.4f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.3f};
    rail_points[2] = {.x = -0.4f, .y = 0.0f};
    core.reset_spine_types();
    core.set_spine_type(0, "3 Pipe")->weight = 0.7f;
    auto* const spine_type = core.set_spine_type(1, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::zamperla_junior_two_pipe_support;
    spine_type->weight = 0.7f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zamperla_junior_two_pipe_support, 1.4f, 0.36, 0.0);
}
}
