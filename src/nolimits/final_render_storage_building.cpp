#include "nolimits/final_render_storage_building.hpp"

#include "engine/linear_algebra.hpp"
#include "nolimits/building_group.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/storage_parameters.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_style.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <math.h>
#include <vector>

namespace nolimits {
namespace {
constexpr double POST_INSET = 0.079375f;
constexpr auto UPPER_MARGIN = 0.3;
constexpr double POST_SIZE = 0.15875f;
constexpr auto ARCH_HALF_SPAN = 0x1.921fb6p-2;
constexpr auto EDGE_SHIFT = 0.079375f;
constexpr auto NEGATIVE_EDGE_SHIFT = -0.079375f;
constexpr auto BEAM_SIZE = 0.15875f;
constexpr auto FOOTER_HEIGHT = 0.3f;
constexpr auto VECTOR_EPSILON = 0x1p-22f;
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);
constexpr auto frame_beam_flags = free_node_flags | SupportFlag::open_caps_for_lods;
constexpr auto rolled_beam_flags = frame_beam_flags | SupportFlag::absolute_roll;
constexpr std::int32_t beam_type = 5;
constexpr std::uint64_t BATCH_LIMIT = 10;

constexpr std::size_t maximum_spine_type = 8;

engine::Vector3<float> forward_axis(engine::Matrix4x3rm<float> const& frame) {
    return {.x = frame.rows[0][2], .y = frame.rows[1][2], .z = frame.rows[2][2]};
}

struct BatchScope {
    SegmentQuadBatch batch;

    BatchScope(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, SteelCatwalkSurface surface, CoasterStyleSettings const* settings,
               std::uint64_t first_color, std::uint64_t second_color)
        : batch(job_state, intern, table, nullptr, surface, settings, first_color, second_color, false, BATCH_LIMIT, true) {}
};

struct FloorShift {
    double largest = 0.0;
    double smallest = 0.0;
    double combined = 0.0;
};

void accumulate_floor_shift(FloorShift& range, double shift) {
    if (shift > 0.0) {
        range.largest = range.largest < shift ? shift : range.largest;
    } else if (shift < 0.0) {
        range.smallest = range.smallest > shift ? shift : range.smallest;
    } else {
        return;
    }
    constexpr double ZERO = 0.0;
    auto const only_positive = range.smallest == 0.0 && !(range.largest == ZERO);
    auto const only_negative = range.largest == 0.0 && !(range.smallest == ZERO);
    auto const positive_choice = only_positive ? range.largest : ZERO;
    range.combined = only_negative ? range.smallest : positive_choice;
}

FloorShift collect_floor_shift(BuildingGroup const* group, CoasterStyle const* style, TrackStyle const* track_style) {
    FloorShift range;
    for (auto const* const section : group->sections) {
        if (section == nullptr) {
            continue;
        }
        if (section->has_friction_tires()) {
            accumulate_floor_shift(range, style->storage.floor_shift_when_transport_a);
        }
        if (section->has_linear_motors()) {
            accumulate_floor_shift(range, style->storage.floor_shift_when_transport_b);
        }
        auto const& segments = section->track()->segmentation()->segments;
        for (auto const* const segment : segments) {
            if (segment->section != section) {
                continue;
            }
            auto const slot = track_style->mapped_slot(segment);
            auto const limited = slot < static_cast<std::int32_t>(maximum_spine_type) ? slot : static_cast<std::int32_t>(maximum_spine_type);
            auto const clamped = limited > 0 ? limited : 0;
            if (static_cast<std::uint32_t>(clamped) > maximum_spine_type - 1) {
                continue;
            }
            accumulate_floor_shift(range, style->storage.floor_shifts_when_spine_type[static_cast<std::size_t>(clamped)]);
        }
    }
    return range;
}

float end_shift_at(BuildingGroup const* group, std::int32_t index, std::int32_t count) {
    if (index == 0) {
        if (group->storage_before) {
            return NEGATIVE_EDGE_SHIFT;
        }
        return group->all_start_track == 0 ? -0.179375f : 0.3f;
    }
    if (index != count) {
        return 0.0f;
    }
    if (group->storage_after) {
        return EDGE_SHIFT;
    }
    return group->all_end_track == 0 ? 0.179375f : -0.3f;
}

engine::Vector3<float> raised_position(SupportFreeNode const* node) {
    auto const zero = 0.0f;
    return {.x = node->free_position.x + zero, .y = node->free_position.y + EDGE_SHIFT, .z = node->free_position.z + zero};
}
}

void Supports::add_storage_ground_support(SupportFreeNode* node, engine::Matrix4x3rm<float> const* frame, std::uint64_t color, double size) {
    auto const* const terrain = coaster->park->terrain.get();
    auto const position = node->free_position;
    engine::Vector3<float> ground = {.x = position.x, .y = 0.0f, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(ground, normal, false);
    auto const ground_height = ground.y;
    auto const level_flags = support_level_flags(0);
    auto const beam_level_flags = support_level_flags(0);
    auto const threshold = static_cast<double>(ground_height + FOOTER_HEIGHT) + 0.1;
    if (!(threshold < static_cast<double>(position.y))) {
        return;
    }
    SupportFlag const beam_flags = beam_level_flags | rolled_beam_flags;
    SupportFlag const footer_flags = level_flags | free_node_flags;
    auto const color_value = static_cast<std::uint32_t>(color);
    auto* const footer = add_footer_support_node(&position, FooterType::steel_round, FooterConnectionStyle::simple, 0.0f, FOOTER_HEIGHT, color_value,
                                                 &footer_flags);
    SupportBeamFrames frames;
    auto const footer_position = footer->position(&frames);
    auto const axis = engine::negated_depth_axis(*frame);
    auto const roll = roll_search_down(&footer_position, &node->free_position, &axis);
    footer->set_rotation(roll);
    auto const size_float = static_cast<float>(size);
    auto* const beam = add_beam(footer, node, beam_type, &beam_flags, size_float, size_float, roll, color_value);
    beam->end_extension = static_cast<float>(size * -0.5);
}

void Supports::build_storage_arch(SupportFreeNode* first, SupportFreeNode* second, std::uint64_t color,
                                    std::vector<SupportFreeNode*>* nodes, std::vector<engine::Vector3<float>>* positions,
                                    std::vector<engine::Vector3<float>>* normals, double size) {
    auto const difference = first->free_position - second->free_position;
    auto const chord = engine::length(difference);
    engine::Vector3<float> direction;
    double half_chord = 0.0;
    if (!(chord < VECTOR_EPSILON)) {
        auto const inverse = 1.0f / chord;
        direction = {.x = difference.x * inverse, .y = difference.y * inverse, .z = difference.z * inverse};
        half_chord = static_cast<double>(chord) * 0.5;
    }
    auto const radius = half_chord / 0x1.87de2b185d541p-2;
    auto const radius_cosine = radius * -0x1.d906bccf3cb87p-1;
    SupportFlag const arch_flags = support_level_flags(0) | frame_beam_flags;
    auto const half_size = size * 0.5;
    auto const span = (size * 0.5 + 0.2) / radius;
    auto const half_chord_float = static_cast<float>(half_chord);
    auto const scaled_z = direction.z * half_chord_float;
    auto const scaled_x = direction.x * half_chord_float;
    auto const scaled_y = direction.y * half_chord_float;
    auto const middle_x = scaled_x + second->free_position.x;
    auto const middle_y = scaled_y + second->free_position.y;
    auto const middle_z = scaled_z + second->free_position.z;
    auto const lift = static_cast<float>(half_size + radius_cosine);
    auto const lift_zero = lift * 0.0f;
    auto const base_z = lift_zero + middle_z;
    auto const center_x = middle_x + lift_zero;
    auto const center_y = middle_y + lift;
    auto const angle_span = span + ARCH_HALF_SPAN;
    nodes->clear();
    positions->clear();
    normals->clear();
    auto const size_float = static_cast<float>(size);
    auto const color_value = static_cast<std::uint32_t>(color);
    SupportFreeNode* previous = nullptr;
    for (std::int32_t step = 0; step != 10 + 1; ++step) {
        auto const parameter = static_cast<double>(step) / 10.0;
        auto const sweep = -parameter * 2.0 - -1.0;
        auto const angle = angle_span * sweep;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        auto const sine_x = static_cast<float>(radius * sine);
        auto const cosine_y = static_cast<float>(radius * cosine);
        auto const cosine_zero = cosine_y * 0.0f;
        auto const direction_z_part = direction.z * sine_x;
        auto const local_z = cosine_zero + direction_z_part;
        auto const point_z = base_z + local_z;
        auto const direction_x_part = direction.x * sine_x;
        auto const direction_y_part = direction.y * sine_x;
        auto const local_x = direction_x_part + cosine_zero;
        auto const local_y = direction_y_part + cosine_y;
        auto const point_x = center_x + local_x;
        auto const point_y = center_y + local_y;
        engine::Vector3<float> const point = {.x = point_x, .y = point_y, .z = point_z};
        positions->push_back(point);
        engine::Vector3<float> const local = {.x = local_x, .y = local_y, .z = local_z};
        auto const local_length = engine::length(local);
        engine::Vector3<float> normal;
        if (!(local_length < VECTOR_EPSILON)) {
            auto const inverse = 1.0f / local_length;
            normal = {.x = local.x * inverse, .y = local.y * inverse, .z = local.z * inverse};
        }
        normals->push_back(normal);
        SupportFlag const node_flags = free_node_flags;
        auto* const node = add_free_support_node(point, &node_flags);
        if (std::fabs(angle) < ARCH_HALF_SPAN) {
            nodes->push_back(node);
        }
        if (previous != nullptr) {
            add_beam(previous, node, beam_type, &arch_flags, size_float, size_float, 0.0f, color_value);
        }
        previous = node;
    }
}

void Supports::build_storage_frame_box(engine::Matrix4x3rm<float> const* frame, SupportFreeNode* first_lower, SupportFreeNode* second_lower,
                                         SupportFreeNode* first_upper, SupportFreeNode* second_upper, std::uint64_t color, SegmentQuadBatch* batch,
                                         float lower_y, float upper_y, float half_width, double size, bool closed) {
    auto const level_flags = support_level_flags(0);
    if (closed) {
        batch->append_quad(&first_lower->free_position, &second_lower->free_position, &second_upper->free_position, &first_upper->free_position);
        return;
    }
    SupportFlag const flags_frame = level_flags | frame_beam_flags;
    SupportFlag const flags_rolled = level_flags | rolled_beam_flags;
    auto const negative_half_width = -half_width;
    engine::Vector3<float> const lower_left_local = {.x = negative_half_width, .y = lower_y, .z = 0.0f};
    engine::Vector3<float> lower_left;
    engine::transform_point_matrix4x3rm_dispatched(*frame, lower_left_local, lower_left);
    engine::Vector3<float> const lower_right_local = {.x = half_width, .y = lower_y, .z = 0.0f};
    engine::Vector3<float> lower_right;
    engine::transform_point_matrix4x3rm_dispatched(*frame, lower_right_local, lower_right);
    engine::Vector3<float> const upper_right_local = {.x = half_width, .y = upper_y, .z = 0.0f};
    engine::Vector3<float> upper_right;
    engine::transform_point_matrix4x3rm_dispatched(*frame, upper_right_local, upper_right);
    engine::Vector3<float> const upper_left_local = {.x = negative_half_width, .y = upper_y, .z = 0.0f};
    engine::Vector3<float> upper_left;
    engine::transform_point_matrix4x3rm_dispatched(*frame, upper_left_local, upper_left);
    SupportFlag node_flags = free_node_flags;
    auto* const lower_left_node = add_free_support_node(lower_left, &node_flags);
    node_flags = free_node_flags;
    auto* const lower_right_node = add_free_support_node(lower_right, &node_flags);
    node_flags = free_node_flags;
    auto* const upper_right_node = add_free_support_node(upper_right, &node_flags);
    node_flags = free_node_flags;
    auto* const upper_left_node = add_free_support_node(upper_left, &node_flags);
    auto const size_float = static_cast<float>(size);
    auto const color_value = static_cast<std::uint32_t>(color);
    auto const right_axis = engine::negated_depth_axis(*frame);
    auto const right_roll = roll_search_down(&lower_right_node->free_position, &upper_right_node->free_position, &right_axis);
    add_beam(lower_right_node, upper_right_node, beam_type, &flags_rolled, size_float, size_float, right_roll, color_value);
    add_beam(upper_right_node, upper_left_node, beam_type, &flags_frame, size_float, size_float, 0.0f, color_value);
    auto const left_axis = engine::negated_depth_axis(*frame);
    auto const left_roll = roll_search_down(&upper_left_node->free_position, &lower_left_node->free_position, &left_axis);
    add_beam(upper_left_node, lower_left_node, beam_type, &flags_rolled, size_float, size_float, left_roll, color_value);
    batch->append_quad(&first_lower->free_position, &lower_left, &upper_left, &first_upper->free_position);
    batch->append_quad(&upper_right, &second_upper->free_position, &first_upper->free_position, &upper_left);
    batch->append_quad(&lower_right, &second_lower->free_position, &second_upper->free_position, &upper_right);
}

void build_storage_building_mesh(engine::OccluderMeshList*, engine::JobState* job_state, CoasterIntern* intern, PathTable* table, std::int32_t,
                                 CoasterStyleSettings* settings, NLSection*, BuildingGroup* group) {
    auto const& sections = group->sections;
    if (sections.empty()) {
        return;
    }
    auto const* const first_section = sections.front();
    if (first_section == nullptr) {
        return;
    }
    auto const* const coaster = first_section->coaster;
    if (coaster == nullptr) {
        return;
    }
    auto const* const style = coaster->style.get();
    if (style == nullptr) {
        return;
    }
    auto const* const track_style = style->track_style.get();
    if (track_style == nullptr) {
        return;
    }
    auto* const supports = coaster->supports.get();
    auto const average_length = group->average_length;
    auto const half_x = style->storage.half_x;
    auto const level_flags = support_level_flags(0);
    auto const& storage_colors = first_section->settings.storage_colors;
    std::uint64_t const color_a = storage_colors[0].channels;
    std::uint64_t const color_b = storage_colors[1].channels;
    std::uint64_t const color_c = storage_colors[2].channels;
    auto const upper_y = style->storage.upper_y;
    auto const floor_shift = collect_floor_shift(group, style, track_style);
    auto const lower_y = style->storage.lower_y;
    auto const count = segment_count(SegmentRounding::nearest, average_length, 4.5);
    auto const section_count = sections.size();
    auto const section_count_32 = static_cast<std::int32_t>(section_count);
    auto const node_count = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(section_count + 1)));
    std::vector<SupportFreeNode*> lower_nodes(node_count);
    std::vector<SupportFreeNode*> upper_nodes(node_count);
    std::vector<SupportFreeNode*> previous_lower_nodes(node_count);
    std::vector<SupportFreeNode*> previous_upper_nodes(node_count);
    std::vector<engine::Matrix4x3rm<float>> frames(node_count);
    std::vector<SupportFreeNode*> arch_nodes;
    std::vector<engine::Vector3<float>> arch_positions;
    std::vector<engine::Vector3<float>> arch_normals;
    std::vector<engine::Vector3<float>> previous_arch_positions;
    std::vector<engine::Vector3<float>> previous_arch_normals;
    BatchScope first_batch(job_state, intern, table, SteelCatwalkSurface::catwalk_floor, settings, color_b, 0xffa0a0a0);
    BatchScope second_batch(job_state, intern, table, SteelCatwalkSurface::corrugated_metal, settings, color_b, color_c);
    BatchScope third_batch(job_state, intern, table, SteelCatwalkSurface::corrugated_metal, settings, color_b, color_c);
    BatchScope fourth_batch(job_state, intern, table, SteelCatwalkSurface::corrugated_metal, settings, color_b, color_c);
    BatchScope fifth_batch(job_state, intern, table, SteelCatwalkSurface::corrugated_roof, settings, color_b, color_a);
    second_batch.batch.set_edges(false, false, false, false);
    third_batch.batch.set_edges(false, false, false, false);
    fourth_batch.batch.set_edges(false, false, false, false);
    fifth_batch.batch.set_edges(false, false, false, false);
    if (count >= 0) {
        SupportFlag const loop_flags = level_flags | frame_beam_flags;
        SupportFlag const rolled_flags = level_flags | rolled_beam_flags;
        auto const base_x = half_x + POST_INSET;
        auto const outer_x = static_cast<float>(base_x + UPPER_MARGIN);
        auto const negative_outer_x = -outer_x;
        auto const lower_float = static_cast<float>((floor_shift.combined + lower_y) - 0.079375f);
        auto const upper_float = static_cast<float>(upper_y + UPPER_MARGIN);
        auto const upper_edge_float = static_cast<float>(upper_y);
        auto const half_x_float = static_cast<float>(base_x);
        auto const last_index = section_count_32 - 1;
        auto const middle_index = static_cast<double>(static_cast<float>(last_index) * 0.5f);
        auto const last_position = static_cast<double>(section_count_32) + -1.0;
        auto const section_limit = section_count_32 > 0 ? section_count_32 : 0;
        for (std::int32_t index = 0; index <= count; ++index) {
            auto const distance = segment_boundary_position(index, count, average_length, average_length, 0.0, average_length);
            auto const end_shift = end_shift_at(group, index, count);
            group->frame_at(&frames[0], distance, 0.0);
            frames[0].translate_locally(negative_outer_x, 0.0f, end_shift);
            if (section_count_32 >= 2) {
                for (std::int32_t section_index = 1; section_index != section_count_32; ++section_index) {
                    group->frame_at(&frames[static_cast<std::size_t>(section_index)], distance, static_cast<double>(section_index) + -0.5);
                    if (!(end_shift == 0.0f)) {
                        frames[static_cast<std::size_t>(section_index)].translate_locally(0.0f, 0.0f, end_shift);
                    }
                }
            }
            group->frame_at(&frames[static_cast<std::size_t>(section_count_32)], distance, last_position);
            frames[static_cast<std::size_t>(section_count_32)].translate_locally(outer_x, 0.0f, end_shift);
            if (section_count_32 >= 0) {
                for (std::int32_t section_index = 0; section_index != section_count_32 + 1; ++section_index) {
                    auto& frame = frames[static_cast<std::size_t>(section_index)];
                    engine::Vector3<float> const lower_local = {.x = 0.0f, .y = lower_float, .z = 0.0f};
                    engine::Vector3<float> lower_position;
                    engine::transform_point_matrix4x3rm_dispatched(frame, lower_local, lower_position);
                    SupportFlag node_flags = free_node_flags;
                    lower_nodes[static_cast<std::size_t>(section_index)] = supports->add_free_support_node(lower_position, &node_flags);
                    engine::Vector3<float> const upper_local = {.x = 0.0f, .y = upper_float, .z = 0.0f};
                    engine::Vector3<float> upper_position;
                    engine::transform_point_matrix4x3rm_dispatched(frame, upper_local, upper_position);
                    node_flags = free_node_flags;
                    upper_nodes[static_cast<std::size_t>(section_index)] = supports->add_free_support_node(upper_position, &node_flags);
                }
                for (std::int32_t section_index = 0; section_index != section_count_32 + 1; ++section_index) {
                    auto const slot = static_cast<std::size_t>(section_index);
                    supports->add_storage_ground_support(lower_nodes[slot], &frames[slot], color_b, POST_SIZE);
                    auto* const lower_node = lower_nodes[slot];
                    auto* const upper_node = upper_nodes[slot];
                    auto const axis = engine::negated_depth_axis(frames[slot]);
                    auto const roll = roll_search_down(&lower_node->free_position, &upper_node->free_position, &axis);
                    auto* const beam = supports->add_beam(lower_node, upper_node, beam_type, &rolled_flags, BEAM_SIZE, BEAM_SIZE, roll,
                                                          static_cast<std::uint32_t>(color_b));
                    beam->start_extension = NEGATIVE_EDGE_SHIFT;
                    beam->end_extension = NEGATIVE_EDGE_SHIFT;
                }
            }
            for (std::int32_t section_index = 0; section_index != section_limit; ++section_index) {
                auto const slot = static_cast<std::size_t>(section_index);
                supports->add_beam(lower_nodes[slot], lower_nodes[slot + 1], beam_type, &loop_flags, BEAM_SIZE, BEAM_SIZE, 0.0f,
                                   static_cast<std::uint32_t>(color_b));
                supports->add_beam(upper_nodes[slot], upper_nodes[slot + 1], beam_type, &loop_flags, BEAM_SIZE, BEAM_SIZE, 0.0f,
                                   static_cast<std::uint32_t>(color_b));
            }
            supports->build_storage_arch(upper_nodes[0], upper_nodes[static_cast<std::size_t>(section_count_32)], color_b, &arch_nodes, &arch_positions,
                                         &arch_normals, POST_SIZE);
            if (index != 0) {
                if (section_count_32 >= 0) {
                    for (std::int32_t section_index = 0; section_index != section_count_32 + 1; ++section_index) {
                        auto const slot = static_cast<std::size_t>(section_index);
                        supports->add_beam(previous_lower_nodes[slot], lower_nodes[slot], beam_type, &loop_flags, BEAM_SIZE, BEAM_SIZE,
                                           0.0f, static_cast<std::uint32_t>(color_b));
                        supports->add_beam(previous_upper_nodes[slot], upper_nodes[slot], beam_type, &loop_flags, BEAM_SIZE, BEAM_SIZE,
                                           0.0f, static_cast<std::uint32_t>(color_b));
                    }
                    if (section_count_32 >= 1) {
                        for (std::int32_t section_index = 0; section_index != section_count_32; ++section_index) {
                            auto const slot = static_cast<std::size_t>(section_index);
                            auto const first = raised_position(previous_lower_nodes[slot]);
                            auto const second = raised_position(previous_lower_nodes[slot + 1]);
                            auto const third = raised_position(lower_nodes[slot + 1]);
                            auto const fourth = raised_position(lower_nodes[slot]);
                            first_batch.batch.append_quad(&first, &second, &third, &fourth);
                        }
                    }
                }
                second_batch.batch.append_quad(&previous_lower_nodes[0]->free_position, &lower_nodes[0]->free_position,
                                               &upper_nodes[0]->free_position, &previous_upper_nodes[0]->free_position);
                auto const last_slot = static_cast<std::size_t>(section_count_32);
                third_batch.batch.append_quad(&previous_lower_nodes[last_slot]->free_position, &lower_nodes[last_slot]->free_position,
                                              &upper_nodes[last_slot]->free_position, &previous_upper_nodes[last_slot]->free_position);
                auto const arch_size = arch_positions.size();
                if (arch_size >= 2) {
                    for (std::size_t arch_index = 1; arch_index < arch_size; ++arch_index) {
                        engine::Matrix4x3rm<float> section_frame;
                        group->frame_at(&section_frame, distance, middle_index);
                        auto const forward = forward_axis(section_frame);
                        auto const current_normal = arch_normals[arch_index];
                        auto const previous_normal = arch_normals[arch_index - 1];
                        auto const previous_arch_previous_normal = previous_arch_normals[arch_index - 1];
                        auto const previous_arch_current_normal = previous_arch_normals[arch_index];
                        auto const current_corner = current_normal * EDGE_SHIFT + arch_positions[arch_index];
                        auto previous_corner = previous_normal * EDGE_SHIFT + arch_positions[arch_index - 1];
                        auto const old_previous_corner = previous_arch_previous_normal * EDGE_SHIFT + previous_arch_positions[arch_index - 1];
                        auto old_current_corner = previous_arch_current_normal * EDGE_SHIFT + previous_arch_positions[arch_index];
                        auto first_corner = current_corner;
                        auto old_previous_adjusted = old_previous_corner;
                        if (index == 1) {
                            auto const shift = group->storage_before ? NEGATIVE_EDGE_SHIFT : -0.5f;
                            auto const shifted_forward = forward * shift;
                            old_previous_adjusted = old_previous_corner - shifted_forward;
                            old_current_corner = old_current_corner - shifted_forward;
                        }
                        if (index == count) {
                            auto const shift = group->storage_after ? NEGATIVE_EDGE_SHIFT : -0.5f;
                            auto const shifted_forward = forward * shift;
                            first_corner = shifted_forward + current_corner;
                            previous_corner = shifted_forward + previous_corner;
                        }
                        fifth_batch.batch.set_edges(true, arch_index == 1, true, arch_index == arch_size - 1);
                        fifth_batch.batch.append_quad_with_normals(&first_corner, &current_normal, &previous_corner, &previous_normal,
                                                                   &old_previous_adjusted, &previous_arch_previous_normal, &old_current_corner,
                                                                   &previous_arch_current_normal, false);
                    }
                }
            }
            previous_arch_positions.assign(arch_positions.begin(), arch_positions.end());
            previous_arch_normals.assign(arch_normals.begin(), arch_normals.end());
            if (index == 0 || index == count) {
                if (section_count_32 >= 0) {
                    for (std::size_t reversed = 0; reversed != static_cast<std::size_t>(section_count_32) + 1; ++reversed) {
                        arch_nodes.push_back(upper_nodes[static_cast<std::size_t>(section_count_32) - reversed]);
                    }
                }
                engine::Matrix4x3rm<float> section_frame;
                group->frame_at(&section_frame, distance, middle_index);
                auto const cap_axis = engine::negated_depth_axis(section_frame);
                auto const polygon_size = arch_nodes.size();
                for (std::size_t fan = 2; fan < polygon_size; ++fan) {
                    auto const first_vertex = arch_nodes[2]->free_position;
                    auto const second_vertex = arch_nodes[(fan + 1) % polygon_size]->free_position;
                    auto const third_vertex = arch_nodes[(fan + 2) % polygon_size]->free_position;
                    fourth_batch.batch.append_triangle(&first_vertex, &cap_axis, &second_vertex, &cap_axis, &third_vertex, &cap_axis, false);
                }
                auto closed = index == 0 && group->all_start_track != 0;
                if (!closed && index == count) {
                    closed = group->all_end_track != 0;
                }
                for (std::int32_t section_index = 0; section_index != section_limit; ++section_index) {
                    auto const slot = static_cast<std::size_t>(section_index);
                    group->frame_at(&section_frame, distance, static_cast<double>(section_index));
                    if (!(end_shift == 0.0f)) {
                        section_frame.translate_locally(0.0f, 0.0f, end_shift);
                    }
                    supports->build_storage_frame_box(&section_frame, lower_nodes[slot], lower_nodes[slot + 1], upper_nodes[slot], upper_nodes[slot + 1],
                                                      color_b, &fourth_batch.batch, lower_float, upper_edge_float, half_x_float, POST_INSET, closed);
                }
            }
            if (section_count_32 >= 0) {
                for (std::size_t slot = 0; slot != static_cast<std::size_t>(section_count_32) + 1; ++slot) {
                    previous_lower_nodes[slot] = lower_nodes[slot];
                    previous_upper_nodes[slot] = upper_nodes[slot];
                }
            }
        }
    }
    first_batch.batch.flush();
    second_batch.batch.flush();
    third_batch.batch.flush();
    fourth_batch.batch.flush();
    fifth_batch.batch.flush();
}
}
