#include "nolimits/zierer_esc900_track_style.hpp"

#include "nolimits/section.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/zierer_force700_track_style.hpp"
#include "nolimits/zierer_tower1200_track_style.hpp"

#include <cstdint>
#include <optional>

namespace nolimits {

namespace {

constexpr double ZIERER_NARROW_CENTER_OFFSET = -0.1;
constexpr std::int32_t ZIERER_SLOT_LIMIT = 2;
constexpr CrossTieFlag zierer_cross_tie_flags =
    CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

engine::Vector2<float> const*zierer_rail_position(engine::Vector2<float> const* points, std::uint32_t index, std::int32_t slot) {
    if (index > (slot == 2 ? 2u : 1u)) {
        return nullptr;
    }
    return &points[index];
}

}

void ZiererTower1200TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                       TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                       double piece_end, double) const {
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.08665f,
        [this, segment, context]() -> std::optional<CenterTube> {
            if (mapped_slot(segment) != 2) {
                return std::nullopt;
            }
            auto const previous_flags =
                context->previous_slot == context->current_slot ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
            auto const next_flags = previous_flags | TubeFlag::end_cap;
            return CenterTube{.radius = 0.0854f,
                              .third_scale = -1.04f,
                              .flags = context->next_slot == context->current_slot ? previous_flags : next_flags};
        },
        zierer_cross_tie_flags,
        [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)) * 0.5; });
}

engine::Vector2<float> const*ZiererTower1200TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return zierer_rail_position(rail_points.data(), index, slot);
}

engine::Vector3<double> ZiererTower1200TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const offset = mapped_slot(segment) == 2 ? -1.04 : ZIERER_NARROW_CENTER_OFFSET;
    return {.x = 0, .y = offset, .z = 0};
}

std::int32_t ZiererTower1200TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const& settings = segment->section->settings;
    switch (settings.type) {
    case SectionType::track:
        if (segment->has_special_track()) {
            return 1;
        }
        break;
    case SectionType::station:
    case SectionType::brake:
    case SectionType::storage:
        if (settings.transport_enabled && settings.transport_type == TransportType::friction_tire) {
            return 1;
        }
        break;
    case SectionType::lift:
        if (settings.lift_type == LiftType::chain) {
            return 1;
        }
        break;
    case SectionType::transport:
        if (settings.transport_type == TransportType::friction_tire) {
            return 1;
        }
        break;
    }
    return clamped_slot(requested, ZIERER_SLOT_LIMIT);
}

void ZiererESC900TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                    TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                    double piece_end, double) const {
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.0825f,
        [this, segment, context]() -> std::optional<CenterTube> {
            if (mapped_slot(segment) != 2) {
                return std::nullopt;
            }
            auto const previous_flags =
                context->previous_slot == context->current_slot ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
            auto const next_flags = previous_flags | TubeFlag::end_cap;
            return CenterTube{.radius = 0.081f,
                              .third_scale = -0.779f,
                              .flags = context->next_slot == context->current_slot ? previous_flags : next_flags};
        },
        zierer_cross_tie_flags,
        [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)) * 0.5; });
}

engine::Vector2<float> const*ZiererESC900TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return zierer_rail_position(rail_points.data(), index, slot);
}

engine::Vector3<double> ZiererESC900TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const offset = mapped_slot(segment) == 2 ? -0x1.9e353f772b021p-1 : ZIERER_NARROW_CENTER_OFFSET;
    return {.x = 0, .y = offset, .z = 0};
}

std::int32_t ZiererESC900TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const& settings = segment->section->settings;
    switch (settings.type) {
    case SectionType::track:
        if (segment->has_special_track()) {
            return 0;
        }
        break;
    case SectionType::station:
    case SectionType::brake:
        if (settings.transport_enabled && settings.transport_type != TransportType::hidden) {
            return 0;
        }
        if (settings.brake_type != BrakeType::hidden) {
            return 0;
        }
        break;
    case SectionType::storage:
        if (settings.transport_enabled && settings.transport_type != TransportType::hidden) {
            return 0;
        }
        break;
    case SectionType::transport:
        if (settings.transport_type != TransportType::hidden) {
            return 0;
        }
        break;
    case SectionType::lift:
        break;
    }
    return clamped_slot(requested, ZIERER_SLOT_LIMIT);
}

engine::Vector3<double> ZiererForce700TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = ZIERER_NARROW_CENTER_OFFSET, .z = 0};
}

}
