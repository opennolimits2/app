#include "nolimits/maurer_x_train_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr CrossTieFlag x_train_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ties_at_ends | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr CrossTieFlag x_train_inner_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr std::int32_t X_TRAIN_SLOT_LIMIT = 2;

constexpr std::int32_t X_TRAIN_CHAIN_SLOT = 2;
}

engine::Vector2<float> const*MaurerXTrainTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return rail_position_up_to(this, index, 1 <= slot && slot <= 2 ? 1 : 2);
}

void MaurerXTrainTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot == 0);
}

engine::Vector3<double> MaurerXTrainTrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const mapped = static_cast<std::uint32_t>(mapped_slot(segment)) - 1;
    return constant_center_offset(mapped < 2 ? -0.08 : -0.8);
}

void MaurerXTrainTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                    TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                    double piece_end, double) const {
    auto const mapped = mapped_slot(segment);
    auto const previous_flags = context->previous_slot == 0 ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
    auto const center_flags = context->next_slot == 0 ? previous_flags : previous_flags | TubeFlag::end_cap;
    auto const inner = 1 <= context->current_slot && context->current_slot <= 2;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.1f,
        [mapped, center_flags]() -> std::optional<CenterTube> {
            if (mapped != 0) {
                return std::nullopt;
            }
            return CenterTube{.radius = 0.39f, .third_scale = -0.6f, .flags = center_flags};
        },
        inner ? x_train_inner_cross_tie_flags : x_train_cross_tie_flags,
        [this, inner](Segment const* measured) {
            auto const weight = static_cast<double>(spine_weight(measured));
            return inner ? weight * 0.5 : weight;
        });
}

std::int32_t MaurerXTrainTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    if (track->special_track() != nullptr) {
        auto const* const special_track = segment->track()->special_track();
        if (special_track->as_switch_track() != nullptr) {
            return X_TRAIN_CHAIN_SLOT;
        }
    }
    auto const* const section = segment->section;
    if (section->has_friction_brakes() || section->has_friction_tires()) {
        return X_TRAIN_CHAIN_SLOT;
    }
    return clamped_slot(requested, X_TRAIN_SLOT_LIMIT);
}

void MaurerXTrainTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xtrain_BRAKE"));
    apply_brake_consts(info, "maurer_xtrain", FIRST_BRAKE_TYPE_NAME);
}

void MaurerXTrainTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "maurer_xtrain", SECOND_BRAKE_TYPE_NAME);
}

void MaurerXTrainTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "maurer_xtrain", FIRST_TRANSPORT_TYPE_NAME);
}

void MaurerXTrainTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("xtrain_LIM"));
    apply_transport_consts(info, "maurer_xtrain", SECOND_TRANSPORT_TYPE_NAME);
}

MaurerXTrainTrackStyle::MaurerXTrainTrackStyle() : TrackStyle(TrackStyleId::maurer_x_train, 1.3) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/maurer_xtrain_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.65f, .y = 0.0f};
    rail_points[1] = {.x = -0.65f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.6f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "3 Pipe Track");
    spine_type = core.set_spine_type(1, "2 Pipe Track (with Diagonals)");
    spine_type->kind = RailConnectorPlacementType::xtrain_two_pipe_connector;
    spine_type->weight = 1.3f;
    spine_type = core.set_spine_type(2, "2 Pipe Track");
    spine_type->kind = RailConnectorPlacementType::xtrain_two_pipe_connector;
    spine_type->weight = 1.3f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::xtrain_two_pipe_connector, 0.38, 0.64, 0.0);
}
}
