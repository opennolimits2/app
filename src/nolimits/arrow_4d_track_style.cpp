#include "nolimits/arrow_4d_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/arrow_4d_slot_boundary.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float TUBE_RADIUS = 0.0762f;

constexpr float RAIL_RADIUS = 0.254f;

constexpr float RAIL_PAIR_OFFSET = 0.4572f;

constexpr float RAIL_DROP = -1.2954f;

constexpr float OUTER_TUBE_OFFSET = 1.1176f;

constexpr double SPINE_OFFSET = 0.65;

constexpr CrossTieFlag spine_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ties_at_ends | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr CrossTieFlag four_spine_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr std::int32_t SPINE_RINGS_PER_REPEAT = 4;

constexpr std::array<std::int8_t, 3> NARROW_RAIL_PAIRS = {0, 1, 2};

constexpr std::array<std::int8_t, 4> WIDE_RAIL_PAIRS = {0, 1, 3, 4};
}

engine::Vector2<float> const*Arrow4DTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (SINGLE_SPINE_SLOT <= slot && slot <= SINGLE_SPINE_LOW_STRESS_SLOT) {
        if (index > 2) {
            return nullptr;
        }
        return &rail_points[NARROW_RAIL_PAIRS[index]];
    }
    if (index > 3) {
        return nullptr;
    }
    return &rail_points[WIDE_RAIL_PAIRS[index]];
}

engine::Vector3<double> Arrow4DTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = -1.5, .z = 0};
}

void Arrow4DTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    stack->add_line(&rail_points[0], &rail_points[5]);
    stack->add_line(&rail_points[5], &rail_points[6]);
    stack->add_line(&rail_points[6], &rail_points[1]);
}

std::int32_t Arrow4DTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    auto const* const section = segment->section;
    auto const& settings = section->settings;
    auto const transport_is_default = [&] { return settings.transport_type == TransportType::friction_tire; };
    switch (settings.type) {
    case SectionType::track:
        if (track->special_track() != nullptr) {
            return SINGLE_SPINE_SLOT;
        }
        break;
    case SectionType::station:
    case SectionType::brake:
    case SectionType::storage:
        if (settings.transport_enabled && transport_is_default()) {
            return TRANSPORT_DEFAULT_SLOT;
        }
        break;
    case SectionType::lift:
        return TRANSPORT_DEFAULT_SLOT;
    case SectionType::transport:
        if (transport_is_default()) {
            return TRANSPORT_DEFAULT_SLOT;
        }
        break;
    }
    return std::clamp(requested, SINGLE_SPINE_SLOT, DOUBLE_SPINE_HIGH_STRESS_SLOT);
}

std::int32_t Arrow4DTrackStyle::has_feature(std::int32_t kind, Segment const* segment) const {
    if (kind != 2) {
        return kind == 0 ? 1 : 0;
    }
    if (segment == nullptr) {
        return 0;
    }
    auto const slot = mapped_slot(segment);
    return DOUBLE_SPINE_SLOT <= slot && slot <= TRANSPORT_DEFAULT_SLOT;
}

void Arrow4DTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("4D_brake");
    apply_brake_consts(info, "4d", FIRST_BRAKE_TYPE_NAME);
}

void Arrow4DTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("4D_LIM");
    apply_brake_consts(info, "4d", SECOND_BRAKE_TYPE_NAME);
}

void Arrow4DTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("4D_tires");
    apply_transport_consts(info, "4d", FIRST_TRANSPORT_TYPE_NAME);
}

void Arrow4DTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("4D_LIM");
    apply_transport_consts(info, "4d", SECOND_TRANSPORT_TYPE_NAME);
}

void Arrow4DTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                              TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                              double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const weight = spine_weight(segment);
    auto const current_slot = context->current_slot;
    auto slot_flags = TubeFlag::spine;
    if (slot_boundary(current_slot, context->previous_slot)) {
        slot_flags |= TubeFlag::start_cap;
    }
    if (slot_boundary(current_slot, context->next_slot)) {
        slot_flags |= TubeFlag::end_cap;
    }
    auto const add_tube = [&](TubeFlag flags_value, float radius, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, radius, width, third_scale,
                                    0.0, 0.0);
    };
    add_tube(TubeFlag::mirrored_rail, TUBE_RADIUS, static_cast<float>(core.track_width * -0.5), 0.0f);
    add_tube(TubeFlag::rail, TUBE_RADIUS, static_cast<float>(core.track_width * 0.5), 0.0f);
    if (SINGLE_SPINE_SLOT <= current_slot && current_slot <= SINGLE_SPINE_LOW_STRESS_SLOT) {
        add_tube(slot_flags, RAIL_RADIUS, 0.0f, RAIL_DROP);
    } else if (DOUBLE_SPINE_SLOT <= current_slot && current_slot <= DOUBLE_SPINE_HIGH_STRESS_SLOT) {
        add_tube(slot_flags, RAIL_RADIUS, -RAIL_PAIR_OFFSET, RAIL_DROP);
        add_tube(slot_flags, RAIL_RADIUS, RAIL_PAIR_OFFSET, RAIL_DROP);
    } else if (current_slot == TRANSPORT_DEFAULT_SLOT) {
        auto const add_spines = [&](double offset) {
            BoxSpineSettings settings;
            auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
            segment_object->add_box_spines(job_state, table, track, SPINE_RINGS_PER_REPEAT, context, &settings, piece_length, piece_start, piece_end,
                                           1.0, 0.28, 0.4, offset, -1.09);
        };
        add_spines(-SPINE_OFFSET);
        add_spines(SPINE_OFFSET);
    }
    add_tube(TubeFlag::four_dimensional_rail, TUBE_RADIUS, -OUTER_TUBE_OFFSET, 0.0f);
    add_tube(TubeFlag::mirrored_four_dimensional_rail, TUBE_RADIUS, OUTER_TUBE_OFFSET, 0.0f);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto cross_tie_flags = current_slot == TRANSPORT_DEFAULT_SLOT ? four_spine_cross_tie_flags : spine_cross_tie_flags;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

Arrow4DTrackStyle::Arrow4DTrackStyle() : TrackStyle(TrackStyleId::arrow_4d, 1.2191999999999998) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("4d/trackstyle.xml"));
    core.piece_spacings.fill(15.0);
    rail_points[0] = {.x = static_cast<float>((core.track_width * -0.5)), .y = 0.0f};
    rail_points[1] = {.x = static_cast<float>((core.track_width * 0.5)), .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -1.2954f};
    rail_points[3] = {.x = -0.4572f, .y = -1.2954f};
    rail_points[4] = {.x = 0.4572f, .y = -1.2954f};
    rail_points[5] = {.x = static_cast<float>((core.track_width * -0.5)), .y = -1.2954f};
    rail_points[6] = {.x = static_cast<float>((core.track_width * 0.5)), .y = -1.2954f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Single Spine");
    spine_type->weight = 1.8f;
    spine_type = core.set_spine_type(1, "Single Spine Low Stress");
    spine_type->weight = 2.0f;
    spine_type = core.set_spine_type(2, "Double Spine");
    spine_type->weight = 1.8f;
    spine_type = core.set_spine_type(3, "Double Spine High Stress");
    spine_type->weight = 1.2f;
    spine_type = core.set_spine_type(4, "");
    spine_type->weight = 2.0f;
}
}
