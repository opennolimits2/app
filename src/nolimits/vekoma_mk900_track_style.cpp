#include "nolimits/vekoma_mk900_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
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
constexpr CrossTieFlag mk900_cross_tie_flags =
    CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::ties_at_ends | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr CrossTieFlag mk900_launch_cross_tie_flags =
    CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

engine::Vector2<float> const*VekomaMK900TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

void VekomaMK900TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                   TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                   double piece_end, double) const {
    auto const inverted = core.inverted;
    auto const radius = inverted ? 0.075f : 0.065f;
    auto const center_tube_scale = inverted ? 0.3f : -0.3f;
    auto const mk911_family = style_id == TrackStyleId::vekoma_mk911 || style_id == TrackStyleId::vekoma_mk913;
    auto const cross_tie_flags = mk911_family ? mk900_launch_cross_tie_flags : mk900_cross_tie_flags;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, radius,
        [center_tube_scale] { return std::optional<CenterTube>(CenterTube{.radius = 0.17f, .third_scale = center_tube_scale}); },
        cross_tie_flags, [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

namespace {
constexpr float MK911_MODULE_X = 0.02f;

constexpr float MK911_BRAKE_Y = 0.43f;

constexpr float MK900_BRAKE_Y = 0.39f;

constexpr float MK913_EDDY_BRAKE_X = 0.245f;

constexpr float MK900_LIMIT_Y = -0.04f;
}

void VekomaMK900TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    if (style_id == TrackStyleId::vekoma_mk911) {
        entry.place_module(*this, MK911_MODULE_X, MK911_BRAKE_Y, 0.0f);
        apply_brake_consts(info, "vek_mk911", FIRST_BRAKE_TYPE_NAME);
        return;
    }
    entry.place_module(*this, 0.0f, MK900_BRAKE_Y, 0.0f);
    if (style_id == TrackStyleId::vekoma_mk913) {
        apply_brake_consts(info, "vek_mk913", FIRST_BRAKE_TYPE_NAME);
        return;
    }
    apply_brake_consts(info, "vek_mk900", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK900TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (style_id == TrackStyleId::vekoma_mk911) {
        apply_brake_consts(info, "vek_mk911", SECOND_BRAKE_TYPE_NAME);
        return;
    }
    if (style_id == TrackStyleId::vekoma_mk913) {
        auto const add_eddy_module = [&](float x) {
            auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/gerst_infinity/gerst_IC_eddy_module"));
            entry.transform.set_rotation_around_z(engine::radians(180.0f));
            entry.transform.translate_locally(x, 0.04f, 0.0f);
        };
        add_eddy_module(-MK913_EDDY_BRAKE_X);
        add_eddy_module(MK913_EDDY_BRAKE_X);
        apply_brake_consts(info, "vek_mk913", SECOND_BRAKE_TYPE_NAME);
        return;
    }
    apply_brake_consts(info, "vek_mk900", SECOND_BRAKE_TYPE_NAME);
    if (!core.inverted) {
        return;
    }
    apply_brake_consts(info, "vek_mk900_inv", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK900TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_wheel"));
    if (style_id == TrackStyleId::vekoma_mk911) {
        entry.place_module(*this, MK911_MODULE_X, MK911_BRAKE_Y, 0.0f);
        apply_transport_consts(info, "vek_mk911", FIRST_TRANSPORT_TYPE_NAME);
        return;
    }
    entry.place_module(*this, 0.0f, MK900_BRAKE_Y, 0.0f);
    if (style_id == TrackStyleId::vekoma_mk913) {
        apply_transport_consts(info, "vek_mk913", FIRST_TRANSPORT_TYPE_NAME);
        return;
    }
    apply_transport_consts(info, "vek_mk900", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK900TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    if (style_id == TrackStyleId::vekoma_mk911) {
        auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/15miscLIM"));
        entry.place_module(*this, MK911_MODULE_X, MK900_LIMIT_Y, 0.0f);
        apply_transport_consts(info, "vek_mk911", SECOND_TRANSPORT_TYPE_NAME);
        return;
    }
    if (style_id == TrackStyleId::vekoma_mk913) {
        apply_transport_consts(info, "vek_mk913", SECOND_TRANSPORT_TYPE_NAME);
        return;
    }
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/15miscLIM"));
    entry.place_module(*this, 0.0f, MK900_LIMIT_Y, 0.0f);
    apply_transport_consts(info, "vek_mk900", SECOND_TRANSPORT_TYPE_NAME);
}

VekomaMK900TrackStyle::VekomaMK900TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 0.9) {
    TrackStyleSpineType* spine_type = nullptr;
    auto const suspended_style = track_style_id == TrackStyleId::vekoma_sfc2 || track_style_id == TrackStyleId::vekoma_mk911 ||
                                 track_style_id == TrackStyleId::vekoma_mk913;
    load_style_file(suspended_style ? engine::FilePath("trackstyles/vek_sfc2_trackstyle.xml")
                                    : engine::FilePath("trackstyles/vek_mk900_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.45f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f,
                      .y = suspended_style ? 0.3f : -0.3f};
    rail_points[2] = {.x = -0.45f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 0.9f;
}
}
