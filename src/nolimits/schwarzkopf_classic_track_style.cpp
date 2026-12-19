#include "nolimits/schwarzkopf_classic_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/device.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float TUBE_RADIUS = 0.0635f;

constexpr float TUBE_OFFSET = 0.45f;

constexpr CrossTieFlag cap_cross_tie_flags =
    CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;

constexpr CrossTieFlag looping_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map;

constexpr CrossTieFlag chain_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr double BOX_SPACING_MINIMUM = 0.3;

constexpr double BOX_WIDTH = 0.68f;
}

void SchwarzkopfClassicTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                          TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                          double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const current_slot = static_cast<std::uint32_t>(context->current_slot);
    auto const previous_slot = static_cast<std::uint32_t>(context->previous_slot);
    auto const next_slot = static_cast<std::uint32_t>(context->next_slot);
    auto cap_flags = TubeFlag::spine;
    if ((current_slot & ~4u) == 0) {
        if ((previous_slot & ~4u) != 0) {
            cap_flags |= TubeFlag::start_cap;
        }
        if ((next_slot & ~4u) != 0) {
            cap_flags |= TubeFlag::end_cap;
        }
    }
    auto first_tube_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &first_tube_flags, piece_length, piece_start, piece_end, TUBE_RADIUS,
                                -TUBE_OFFSET, 0.0f, 0.0, 0.0);
    auto second_tube_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &second_tube_flags, piece_length, piece_start, piece_end, TUBE_RADIUS,
                                TUBE_OFFSET, 0.0f, 0.0, 0.0);
    auto const weight = spine_weight(segment);
    auto const add_cross_ties = [&](CrossTieFlag flags, double segment_length) {
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &flags, nullptr, piece_length, piece_start, piece_end,
                                       segment_length, 0.0);
    };
    if ((current_slot & ~4u) == 0) {
        auto cap_tube_flags = cap_flags;
        lod_set.set().add_tube_lods(job_state, table, track, context, &cap_tube_flags, piece_length, piece_start, piece_end, 0.1905f, 0.0f,
                                    -0.157f, 0.0, 0.0);
        add_cross_ties(cap_cross_tie_flags, static_cast<double>(weight * 0.5f));
    } else if (current_slot == 3) {
        add_cross_ties(chain_cross_tie_flags, static_cast<double>(weight));
    } else if (current_slot == 2) {
        auto const point_count = context->point_count;
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        BoxSpineSettings box_settings;
        box_settings.start_cap = previous_slot != 2;
        box_settings.end_cap = next_slot != 2;
        box_settings.second_material = true;
        auto const spacing_estimate = piece_length * 1.5 / static_cast<double>(point_count);
        auto const limited = std::fmin(spacing_estimate, 1.3);
        auto const spacing = spacing_estimate > BOX_SPACING_MINIMUM ? limited : BOX_SPACING_MINIMUM;
        auto const ring_estimate = 3.0 / spacing;
        auto const rounding = ring_estimate < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
        auto const rings = static_cast<std::int32_t>(ring_estimate + rounding);
        segment_object->add_box_spines(job_state, table, track, rings > 1 ? rings : 1, context, &box_settings, piece_length, piece_start,
                                       piece_end, spacing, BOX_WIDTH, BOX_WIDTH, 0.0, -0.49f);
        add_cross_ties(looping_cross_tie_flags, static_cast<double>(weight * 0.5f));
    } else if (current_slot == 1) {
        add_cross_ties(looping_cross_tie_flags, static_cast<double>(weight * 0.5f));
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

namespace {
constexpr std::int32_t SLOT_LIMIT = 4;

constexpr std::int32_t CHAIN_SLOT = 3;

constexpr double DEFAULT_CENTER_OFFSET = -0.3;
}

engine::Vector2<float> const*SchwarzkopfClassicTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (slot == 1 || slot == 3) {
        return index > 1 ? nullptr : &rail_points[index];
    }
    if (slot == 2) {
        if (index > 3) {
            return nullptr;
        }
        if (index == 3) {
            return &rail_points[4];
        }
        if (index == 2) {
            return &rail_points[3];
        }
        return &rail_points[index];
    }
    return index > 2 ? nullptr : &rail_points[index];
}

engine::Vector3<double> SchwarzkopfClassicTrackStyle::center_offset(Segment const* segment, std::int32_t slot) const {
    auto const mapped = mapped_slot(segment);
    if (mapped == 3 || mapped == 1) {
        return {.x = 0, .y = slot == 2 ? DEFAULT_CENTER_OFFSET : -0.05, .z = 0};
    }
    if (mapped == 2) {
        return {.x = 0, .y = -0x1.f5c29p-2, .z = 0};
    }
    return {.x = 0, .y = DEFAULT_CENTER_OFFSET, .z = 0};
}

void SchwarzkopfClassicTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    if (slot < 1 || slot > 3) {
        if (slot != 4 && slot != 0) {
            return;
        }
        stack->add_line(&rail_points[0], &rail_points[2]);
        stack->add_line(&rail_points[2], &rail_points[1]);
        return;
    }
    stack->add_line(&rail_points[0], &rail_points[1]);
}

std::int32_t SchwarzkopfClassicTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    if (track->special_track() != nullptr) {
        auto const* const special_track = segment->track()->special_track();
        if (special_track->as_switch_track() != nullptr) {
            return CHAIN_SLOT;
        }
    }
    auto const* const section = segment->section;
    auto const* const transport = section->transport.get();
    auto const* const brake = section->brake.get();
    auto const spinning = transport != nullptr && transport->slot_kind == TransportShape::friction_tire;
    auto const friction = brake != nullptr && brake->slot == DeviceSlot::first;
    if (transport != nullptr && transport->is_linear_motor()) {
        return CHAIN_SLOT;
    }
    auto const magnetic = brake != nullptr && brake->slot == DeviceSlot::second;
    if (spinning || friction || magnetic) {
        return CHAIN_SLOT;
    }
    auto const limited = requested < SLOT_LIMIT ? requested : SLOT_LIMIT;
    return limited > 0 ? limited : 0;
}

void SchwarzkopfClassicTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "schwarzkopf", FIRST_BRAKE_TYPE_NAME);
}

void SchwarzkopfClassicTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_limiting_module();
    apply_brake_consts(info, "schwarzkopf", SECOND_BRAKE_TYPE_NAME);
}

void SchwarzkopfClassicTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "schwarzkopf", FIRST_TRANSPORT_TYPE_NAME);
}

void SchwarzkopfClassicTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_limiting_module();
    apply_transport_consts(info, "schwarzkopf", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
constexpr std::uint32_t THREE_PIPE_TRACK_INDEX = 0;

constexpr std::uint32_t TWO_PIPE_DIAGONAL_TRACK_INDEX = 1;

constexpr std::uint32_t LOOPING_BOX_SPINE_INDEX = 2;

constexpr std::uint32_t TWO_PIPE_TRACK_INDEX = 3;

constexpr std::uint32_t TRANSPORTABLE_THREE_PIPE_TRACK_INDEX = 4;
}

SchwarzkopfClassicTrackStyle::SchwarzkopfClassicTrackStyle() : TrackStyle(TrackStyleId::schwarzkopf_classic, 0.9) {
    load_style_file(engine::FilePath("schwarzkopf/trackstyle_classic.xml"));
    rail_points[0] = {.x = static_cast<float>(core.track_width * -0.5), .y = 0.0f};
    rail_points[1] = {.x = static_cast<float>(core.track_width * 0.5), .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.157f};
    rail_points[3] = {.x = -0.34f, .y = -0.83f};
    rail_points[4] = {.x = 0.34f, .y = -0.83f};
    core.tire_lift_motor_sound_type = LiftMotorSoundType::thriller_and_olympia;
    core.reset_spine_types();
    auto* spine_type = core.set_spine_type(THREE_PIPE_TRACK_INDEX, "3 Pipe Track");
    spine_type->allows_support_cross_ties = false;
    spine_type->weight = 1.3f;
    spine_type = core.set_spine_type(TWO_PIPE_DIAGONAL_TRACK_INDEX, "2 Pipe Track (with Diagonals)");
    spine_type->kind = RailConnectorPlacementType::schwarz_900_two_tube;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(LOOPING_BOX_SPINE_INDEX, "Looping Box Spine");
    spine_type->allows_support_cross_ties = false;
    spine_type->weight = 1.1f;
    spine_type = core.set_spine_type(TWO_PIPE_TRACK_INDEX, "2 Pipe Track");
    spine_type->kind = RailConnectorPlacementType::schwarz_900_two_tube;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(TRANSPORTABLE_THREE_PIPE_TRACK_INDEX, "3 Pipe Track (Transportable)");
    spine_type->allows_support_cross_ties = false;
    spine_type->weight = 1.3f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::schwarz_900_two_tube, 1.6, 0.22, 0.0);
}
}
