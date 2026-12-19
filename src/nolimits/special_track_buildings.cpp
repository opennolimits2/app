#include "nolimits/coaster.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/park.hpp"
#include "nolimits/special_track_building.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_distance.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {

constexpr std::int32_t SUPPORT_LEVEL = 1;
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);
constexpr auto beam_flags_base = free_node_flags | SupportFlag::open_caps_for_lods;
constexpr auto footer_flags_base = static_cast<SupportFlag>(0x44000000);
constexpr auto footer_beam_flags_base = static_cast<SupportFlag>(0x44000000) | SupportFlag::open_caps_for_lods | SupportFlag::absolute_roll;
constexpr auto THIN_BEAM = 0.1524f;
constexpr auto BEAM_REAR_OFFSET = 0.4572f;
constexpr auto BORDER_LIMIT = 0.8f;
constexpr auto POST_SIZE = 0.0762f;
constexpr auto POST_OFFSET = 0.0381f;
constexpr auto MOUNT_CLEARANCE = 0.02f;
constexpr auto MOUNT_BEAM_THICK = 0.06f;
constexpr auto MOUNT_POST_X = 0.35f;
constexpr auto MOUNT_POST_NEGATIVE_X = -0.35f;

}

void Supports::add_track_mount_beams(NLCoaster const* coaster, Track const* track, float first, float second, float third, bool inverted) {
    auto const track_index = track->is_movable_branch() ? coaster->find_track_index(track) : -1;
    SupportCacheIndexScope const scope{.supports = this, .previous = current_cache_index};
    current_cache_index = track_index;
    auto const level_flags = support_level_flags(SUPPORT_LEVEL);
    auto const middle = static_cast<float>(static_cast<double>(first) * 0.5 + static_cast<double>(second) * 0.5);
    auto const beam_size = inverted ? MOUNT_BEAM_THICK : 0.03f;
    auto const rear_offset = inverted ? MOUNT_BEAM_THICK : 0.04f;
    auto const rear = rear_offset + third;
    auto* const rear_left = add_free_node_at({.x = MOUNT_POST_NEGATIVE_X, .y = middle, .z = rear}, free_node_flags);
    auto* const rear_right = add_free_node_at({.x = MOUNT_POST_X, .y = middle, .z = rear}, free_node_flags);
    auto const front = third - rear_offset;
    auto* const front_left = add_free_node_at({.x = MOUNT_POST_NEGATIVE_X, .y = middle, .z = front}, free_node_flags);
    auto* const front_right = add_free_node_at({.x = MOUNT_POST_X, .y = middle, .z = front}, free_node_flags);
    auto const height_difference = std::fabs(first - second);
    auto const flags = level_flags | beam_flags_base;
    add_beam_between(this, rear_left, rear_right, 8, flags, beam_size, height_difference, inverted ? engine::radians(180.0f) : 0.0f);
    add_beam_between(this, front_left, front_right, 8, flags, beam_size, height_difference, inverted ? 0.0f : engine::radians(180.0f));
}

void place_special_track_building(engine::JobState*, CoasterIntern*, PathTable*, NLCoaster* coaster, engine::Matrix4x3rm<float> const* frame,
                                  SpecialTrackBuilding const* building) {
    auto const wooden_track = building->wooden_track;
    auto const inverted = building->inverted;
    Track track;
    if (building->track_slot != -1) {
        auto const slot = static_cast<std::size_t>(static_cast<std::int64_t>(building->track_slot));
        ASSERT_VECTOR_INDEX(slot, coaster->tracks.size());
        track = coaster->tracks[slot];
    }
    auto const offset_y = building->offset_y;
    auto const track_mount = building->track_mount;
    auto const extent_z = building->extent_z;
    auto const mount_height = building->mount_height;
    auto const extent_x = building->extent_x;
    auto const node_level = support_level_flags(SUPPORT_LEVEL);
    auto* const supports = coaster->supports.get();
    auto const beam_thickness = !inverted ? THIN_BEAM : 0.254f;
    auto const rear_offset = !inverted ? THIN_BEAM : BEAM_REAR_OFFSET;
    auto const border_candidate = extent_z * 0.2f;
    auto const border = border_candidate < BORDER_LIMIT ? border_candidate : BORDER_LIMIT;
    auto const total_x = beam_thickness + extent_x;
    auto const column_count = segment_count(SegmentRounding::nearest, static_cast<double>(total_x), 6.0);
    auto const row_count = segment_count(SegmentRounding::nearest, static_cast<double>(extent_z), 8.0);
    auto const column_count_float = static_cast<float>(column_count);
    float column_step = 0;
    if (column_count >= 1) {
        column_step = total_x / column_count_float;
    }
    auto const row_count_float = static_cast<float>(row_count);
    float row_step = 0;
    if (row_count >= 1) {
        row_step = extent_z / row_count_float;
    }
    std::vector<SupportFreeNode*> columns;
    auto const column_total = static_cast<std::uint32_t>(column_count) + 1;
    if (column_total != 0) {
        columns.resize(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(column_total))));
    }
    auto const placed_beam_flags = beam_flags_base | node_level;
    if (row_count >= 0 && column_count >= 0) {
        auto const lower_edge = beam_thickness * -0.5f;
        auto const upper_y = beam_thickness * 0.5f + BEAM_REAR_OFFSET;
        auto const lower_y = lower_edge - rear_offset;
        auto const node_y = !inverted ? lower_y : upper_y;
        auto const footer_type = wooden_track ? FooterType::wood_round : FooterType::steel_round;
        auto const connection_style = wooden_track ? FooterConnectionStyle::extended_a : FooterConnectionStyle::simple;
        auto const footer_beam_type = wooden_track ? 6 : 1;
        auto const footer_flags = footer_flags_base | node_level;
        auto const footer_beam_flags = footer_beam_flags_base | node_level;
        auto const column_start = column_count_float * -0.5f * column_step;
        auto const row_start = row_count_float * -0.5f * row_step;
        auto const beam_thickness_as_double = static_cast<double>(beam_thickness);
        for (std::int32_t row = 0;; ++row) {
            auto const row_z = static_cast<float>(row) * row_step + row_start;
            SupportFreeNode* previous = nullptr;
            for (std::uint64_t column = 0; column != column_total; ++column) {
                auto const column_x = static_cast<float>(static_cast<std::int32_t>(column)) * column_step + column_start;
                auto const position = transformed_point(*frame, {.x = column_x, .y = node_y, .z = row_z});
                auto* const above = columns[column];
                auto* const node = supports->add_free_node_at(position, free_node_flags);
                if (previous != nullptr) {
                    add_beam_between(supports, previous, node, 4, placed_beam_flags, beam_thickness, beam_thickness, 0.0f);
                }
                if (above != nullptr) {
                    add_beam_between(supports, above, node, 4, placed_beam_flags, beam_thickness, beam_thickness, 0.0f);
                }
                columns[column] = node;
                if (column == 0 || column == static_cast<std::uint64_t>(static_cast<std::uint32_t>(column_count))) {
                    auto const rotation = std::atan2(-frame->rows[0][2], frame->rows[2][2]);
                    auto const footer_count = supports->footer_nodes.size();
                    auto* const footer = supports->add_footer_support_node(&position, footer_type, connection_style, rotation, 0.3f, no_color,
                                                                           &footer_flags);
                    bool above_ground = false;
                    float ground_height = 0;
                    auto const height = footer->ground_state(coaster->park->terrain.get(), &above_ground, &ground_height);
                    if (above_ground && static_cast<double>(node->free_position.y) + beam_thickness_as_double * -0.5 > static_cast<double>(height)) {
                        auto* const beam = add_beam_between(supports, footer, node, footer_beam_type, footer_beam_flags, beam_thickness,
                                                            beam_thickness, rotation);
                        beam->end_extension = lower_edge;
                    } else {
                        supports->remove_footer_node_at(static_cast<std::int32_t>(footer_count));
                    }
                }
                previous = node;
            }
            if (row == row_count) {
                break;
            }
        }
    }
    auto const right_x = total_x * 0.5f;
    auto const left_x = -(total_x * 0.5f);
    auto const near_z = extent_z * -0.5f + border;
    auto const far_z = -(extent_z * -0.5f) - border;
    auto const beam_y = !inverted ? -0.0762f : 0.2286f;
    if (inverted) {
        auto* const near_left = supports->add_free_node_at(transformed_point(*frame, {.x = left_x, .y = beam_y, .z = near_z}), free_node_flags);
        auto* const near_right = supports->add_free_node_at(transformed_point(*frame, {.x = right_x, .y = beam_y, .z = near_z}), free_node_flags);
        add_beam_between(supports, near_left, near_right, 4, placed_beam_flags, THIN_BEAM, BEAM_REAR_OFFSET, engine::radians(180.0f));
        auto const mount_y = offset_y + MOUNT_CLEARANCE;
        if (track_mount && track.base_track != nullptr) {
            supports->add_track_mount_beams(coaster, &track, mount_height, mount_y, near_z, true);
        }
        auto* const far_left = supports->add_free_node_at(transformed_point(*frame, {.x = left_x, .y = beam_y, .z = far_z}), free_node_flags);
        auto* const far_right = supports->add_free_node_at(transformed_point(*frame, {.x = right_x, .y = beam_y, .z = far_z}), free_node_flags);
        add_beam_between(supports, far_left, far_right, 4, placed_beam_flags, THIN_BEAM, BEAM_REAR_OFFSET, engine::radians(180.0f));
        if (track_mount && track.base_track != nullptr) {
            supports->add_track_mount_beams(coaster, &track, mount_height, mount_y, far_z, true);
        }
        return;
    }
    auto const near_left_position = transformed_point(*frame, {.x = left_x, .y = beam_y, .z = near_z});
    auto* const near_left_first = supports->add_free_node_at(near_left_position, free_node_flags);
    auto* const near_left_second = supports->add_free_node_at(near_left_position, free_node_flags);
    auto const near_right_position = transformed_point(*frame, {.x = right_x, .y = beam_y, .z = near_z});
    auto* const near_right_first = supports->add_free_node_at(near_right_position, free_node_flags);
    auto* const near_right_second = supports->add_free_node_at(near_right_position, free_node_flags);
    add_beam_between(supports, near_right_first, near_left_first, 3, placed_beam_flags, POST_SIZE, rear_offset, 0.0f)
        ->set_offsets(POST_OFFSET, 0.0f, 0.0f, 0.0f);
    add_beam_between(supports, near_left_second, near_right_second, 3, placed_beam_flags, POST_SIZE, rear_offset, 0.0f)
        ->set_offsets(POST_OFFSET, 0.0f, 0.0f, 0.0f);
    auto const mount_y = offset_y - rear_offset + MOUNT_CLEARANCE;
    if (track_mount && track.base_track != nullptr) {
        supports->add_track_mount_beams(coaster, &track, mount_y, mount_height, near_z, false);
    }
    auto const far_left_position = transformed_point(*frame, {.x = left_x, .y = beam_y, .z = far_z});
    auto* const far_left_first = supports->add_free_node_at(far_left_position, free_node_flags);
    auto* const far_left_second = supports->add_free_node_at(far_left_position, free_node_flags);
    auto const far_right_position = transformed_point(*frame, {.x = right_x, .y = beam_y, .z = far_z});
    auto* const far_right_first = supports->add_free_node_at(far_right_position, free_node_flags);
    auto* const far_right_second = supports->add_free_node_at(far_right_position, free_node_flags);
    add_beam_between(supports, far_right_first, far_left_first, 3, placed_beam_flags, POST_SIZE, rear_offset, 0.0f)
        ->set_offsets(POST_OFFSET, 0.0f, 0.0f, 0.0f);
    add_beam_between(supports, far_left_second, far_right_second, 3, placed_beam_flags, POST_SIZE, rear_offset, 0.0f)
        ->set_offsets(POST_OFFSET, 0.0f, 0.0f, 0.0f);
    if (track_mount && track.base_track != nullptr) {
        supports->add_track_mount_beams(coaster, &track, mount_y, mount_height, far_z, false);
    }
}

}
