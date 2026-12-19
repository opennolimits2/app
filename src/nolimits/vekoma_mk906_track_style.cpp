#include "nolimits/vekoma_mk906_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr CenterTube MK906_CENTER_TUBE = {.radius = 0.16f, .third_scale = -0.3f};

constexpr CrossTieFlag mk906_cross_tie_flags =
    CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

engine::Vector2<float> const*VekomaMK906TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

engine::Vector3<double> VekomaMK906TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return signed_center_offset(-0x1.d70a3d70a3d7p-2, 0x1.d70a3d70a3d7p-2);
}

void VekomaMK906TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    entry.place_module(*this, -0.22f, 0.45f, 0.0f);
    apply_brake_consts(info, "vek_mk906", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK906TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_mk906", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK906TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/vek_mk906/frictiontire"));
    apply_transport_consts(info, "vek_mk906", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK906TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/vek_mk906/lim"));
    apply_transport_consts(info, "vek_mk906", SECOND_TRANSPORT_TYPE_NAME);
}

void VekomaMK906TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                   TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                   double piece_end, double) const {
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.07f,
        [] { return std::optional<CenterTube>(MK906_CENTER_TUBE); }, mk906_cross_tie_flags,
        [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

VekomaMK906TrackStyle::VekomaMK906TrackStyle() : TrackStyle(TrackStyleId::vekoma_mk906, 0.9) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("base:data/coasterstyles/vek_mk900_stc_track/vek_mk906_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.45f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.3f};
    rail_points[2] = {.x = -0.45f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 0.9f;
}
}
