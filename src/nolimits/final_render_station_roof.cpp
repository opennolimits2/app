#include "nolimits/final_render_station_building.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/station_layout.hpp"
#include "nolimits/final_render_station.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/station_scene_objects.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/support_flags.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t CEIL_SEGMENT_DIVISOR = 3;

constexpr std::uint64_t ROOF_BATCH_LIMIT = 1000;
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000U);
constexpr auto beam_flags_base = free_node_flags | SupportFlag::absolute_roll;
constexpr std::int32_t beam_type = 5;
constexpr auto HALF = 0.5;
constexpr auto GABLE_THICKNESS = 0.09144f;
constexpr auto FRONT_BEAM_SIZE = 0.1524f;
constexpr auto BACK_BEAM_SIZE = 0.127f;
constexpr auto STRIP_MARGIN = 0.02f;
constexpr auto EAVE_RATIO = 0.8f;
constexpr auto PURLIN_OFFSET = 0.66f;
constexpr auto LENGTH_MARGIN = 0.5f;
constexpr std::int32_t REFERENCE_SEGMENT_COUNT = 20;

struct QuadBatchScope {
    SegmentQuadBatch batch;

    QuadBatchScope(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track, CoasterStyleSettings const* settings,
                   std::uint64_t first_color, std::uint64_t second_color)
        : batch(job_state, intern, table, track, SteelCatwalkSurface::station_roof, settings, first_color, second_color, false, ROOF_BATCH_LIMIT, true) {}
};

struct RoofBuild {
    Supports* supports;
    std::uint32_t color;

    SupportBeam* beam_between(SupportFreeNode* start, SupportFreeNode* end, engine::Matrix4x3rm<float> const& frame, float size) const {
        auto const axis = engine::negated_depth_axis(frame);
        auto const roll = roll_search_down(&start->free_position, &end->free_position, &axis);
        auto const flags = support_flags_from_properties(0) | beam_flags_base;
        auto* const beam = supports->add_beam(start, end, beam_type, &flags, size, size, roll, color);
        beam->end_extension = -0.0762f;
        return beam;
    }

    SupportFreeNode* node_at(engine::Vector3<float> const& position) const {
        auto const flags = free_node_flags;
        return supports->add_free_support_node(position, &flags);
    }
};
}

void build_station_roof_mesh(NLFinalRenderElement*, engine::JobState* job_state, CoasterIntern* intern, PathTable* table, std::int32_t,
                             CoasterStyleSettings* settings, NLSection* section, bool, StationPair* pair) {
    auto* const coaster = section->coaster;
    auto* const supports = coaster->supports.get();
    auto const* const track = section->track();
    auto const* const style = coaster->style.get();
    StationLayout layout(section, pair);
    bool previous_matches = false;
    bool next_matches = false;
    station_neighbor_matches(section, &previous_matches, &next_matches);
    auto const segment_count = layout.segment_count;
    auto const segments_third = segment_count / CEIL_SEGMENT_DIVISOR;
    ASSERT(segment_count == segments_third * CEIL_SEGMENT_DIVISOR);
    auto const& station = style->station;
    auto const upper_extent = station.upper_width * HALF + station.post_x;
    auto const inner_extent = station.inner_width * HALF + 0.0635f;
    auto const half_width = upper_extent < inner_extent ? inner_extent : upper_extent;
    auto const left_extent = layout.left_extent();
    auto const fraction = engine::random_fraction();
    auto* const color_section = pair != nullptr ? pair->first : section;
    auto const color = color_section->settings.station_colors[0].channels;
    QuadBatchScope scope(job_state, intern, table, track, settings, 0xff404c7bULL, 0xffffffffULL);
    scope.batch.set_raised(true);
    scope.batch.set_explicit_texture_coordinates(true);
    auto const upper_edge = static_cast<double>(station.y) + station.ceiling_height;
    auto const right_extent = layout.right_extent();
    auto const shifted_height = [](float height, double shift) {
        return static_cast<float>(shift + static_cast<double>(height));
    };
    RoofBuild const build = {.supports = supports, .color = color};
    engine::Matrix4x3rm<float> frame;
    auto const slope_normal = [&frame](float angle) {
        auto const sine = std::sin(angle + engine::radians(90.0f));
        auto const cosine = std::cos(angle + engine::radians(90.0f));
        engine::Vector3<float> const direction = {.x = cosine, .y = sine, .z = 0.0f};
        return frame.rotate_vector(direction);
    };
    std::array<engine::Vector3<float>, 5> ridge;
    std::array<engine::Vector3<float>, 5> previous_ridge;
    auto running_length = 0.0;
    auto const texture_base = static_cast<double>(static_cast<float>(fraction * 100.0));
    for (std::int32_t index = 0; index <= segments_third; ++index) {
        auto const gap = layout.segment_frame(frame, index, segments_third, true, true, 0.0);
        auto const half_gap = gap * HALF;
        auto const left_position = static_cast<float>(left_extent + half_gap);
        auto const point_height = station.y;
        auto const is_last = segments_third == index;
        auto const last_depth = is_last ? GABLE_THICKNESS : 0.0f;
        auto const depth = index == 0 ? -GABLE_THICKNESS : last_depth;
        auto const left_x = GABLE_THICKNESS - left_position;
        auto const inner_left = static_cast<float>(half_width - half_gap);
        auto const outer_left = static_cast<float>(half_gap - half_width);
        auto const outer_right = static_cast<float>(half_width + half_gap);
        auto const right_position = static_cast<float>(right_extent + half_gap);
        auto const right_x = right_position + -GABLE_THICKNESS;
        auto const negative_half_width = -half_width;
        auto const far_left = static_cast<float>(negative_half_width - half_gap);
        std::array<engine::Vector3<float>, 13> points = {{
            {left_x, point_height, depth},
            {left_x, point_height, depth},
            {right_x, point_height, depth},
            {right_x, point_height, depth},
            {far_left, point_height, depth},
            {far_left, point_height, depth},
            {outer_right, point_height, depth},
            {outer_right, point_height, depth},
            {0.0f, point_height, depth},
            {outer_left, point_height, depth},
            {outer_left, point_height, depth},
            {inner_left, point_height, depth},
            {inner_left, point_height, depth},
        }};
        engine::Vector3<float> transformed;
        for (auto& point : points) {
            engine::transform_point_matrix4x3rm_dispatched(frame, point, transformed);
            point = transformed;
        }
        auto const current_height = static_cast<double>(station.y);
        auto const low_shift = static_cast<double>(station.y) - current_height;
        auto const high_shift = upper_edge - current_height;
        points[0].y = shifted_height(points[0].y, low_shift);
        points[1].y = shifted_height(points[1].y, high_shift);
        points[2].y = shifted_height(points[2].y, low_shift);
        points[3].y = shifted_height(points[3].y, high_shift);
        points[4].y = shifted_height(points[4].y, low_shift);
        points[5].y = shifted_height(points[5].y, high_shift);
        points[6].y = shifted_height(points[6].y, low_shift);
        points[7].y = shifted_height(points[7].y, high_shift);
        points[8].y = shifted_height(points[8].y, high_shift);
        points[9].y = shifted_height(points[9].y, low_shift);
        points[10].y = shifted_height(points[10].y, high_shift);
        points[11].y = shifted_height(points[11].y, low_shift);
        points[12].y = shifted_height(points[12].y, high_shift);
        auto* const first_node = build.node_at(points[0]);
        auto* const second_node = build.node_at(points[1]);
        auto* const third_node = build.node_at(points[2]);
        auto* const fourth_node = build.node_at(points[3]);
        build.beam_between(first_node, second_node, frame, FRONT_BEAM_SIZE);
        build.beam_between(third_node, fourth_node, frame, FRONT_BEAM_SIZE);
        layout.left_roof_edge = second_node->free_position;
        layout.roof_apex = points[8];
        layout.right_roof_edge = fourth_node->free_position;
        layout.roof_set = true;
        auto const run_start = (index | (previous_matches ? 1 : 0)) == 0;
        auto const run_end = !next_matches && segments_third == index;
        auto crossbeam = false;
        if (run_start || run_end) {
            crossbeam = !station.no_rafter_crossbeam || layout.has_parallel_section;
        }
        auto const truss_flags = free_node_flags;
        supports->build_roof_truss(&truss_flags, color, &layout, &frame, run_start, run_end, crossbeam, &ridge[0], &ridge[1], &ridge[2],
                                   &ridge[3], &ridge[4]);
        auto const angle_first = engine::elevation_angle(ridge[0], ridge[1]);
        auto const angle_second = engine::elevation_angle(ridge[2], ridge[4]);
        auto const angle_third = engine::elevation_angle(ridge[3], ridge[4]);
        auto const first_normal = slope_normal(angle_first);
        auto const angle_fourth = engine::elevation_angle(ridge[0], ridge[2]);
        auto const second_normal = slope_normal(angle_fourth);
        auto const third_normal = slope_normal(angle_second);
        auto const fourth_normal = slope_normal(angle_third);
        auto next_length = running_length;
        if (index != 0) {
            engine::Vector3<float> const up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
            auto const previous_distance = engine::length(previous_ridge[2] - ridge[2]);
            next_length = running_length + static_cast<double>(previous_distance);
            auto const front_v = static_cast<float>(texture_base - next_length);
            auto const back_v = static_cast<float>(texture_base - running_length);
            auto const first_span = engine::length(ridge[1] - ridge[0]);
            auto const first_end = first_span + STRIP_MARGIN;
            auto const is_second_segment = index == 1;
            auto const is_last_segment = segments_third == index;
            engine::Vector2<float> coordinates_first = {.x = front_v, .y = STRIP_MARGIN};
            engine::Vector2<float> coordinates_second = {.x = back_v, .y = STRIP_MARGIN};
            engine::Vector2<float> coordinates_third = {.x = back_v, .y = first_end};
            engine::Vector2<float> coordinates_fourth = {.x = front_v, .y = first_end};
            scope.batch.set_texture_coordinates(&coordinates_first, &coordinates_second, &coordinates_third, &coordinates_fourth);
            scope.batch.set_edges(true, is_second_segment, false, is_last_segment);
            scope.batch.append_quad_with_normals(&ridge[0], &first_normal, &previous_ridge[0], &first_normal, &previous_ridge[1],
                                                   &second_normal, &ridge[1], &second_normal, true);
            auto const second_span = engine::length(ridge[2] - ridge[1]);
            auto const second_end = second_span + first_end;
            coordinates_first = {.x = front_v, .y = first_end};
            coordinates_second = {.x = back_v, .y = first_end};
            coordinates_third = {.x = back_v, .y = second_end};
            coordinates_fourth = {.x = front_v, .y = second_end};
            scope.batch.set_texture_coordinates(&coordinates_first, &coordinates_second, &coordinates_third, &coordinates_fourth);
            scope.batch.set_edges(false, is_second_segment, false, is_last_segment);
            scope.batch.append_quad_with_normals(&ridge[1], &second_normal, &previous_ridge[1], &second_normal, &previous_ridge[2],
                                                   &up, &ridge[2], &up, true);
            auto const third_span = engine::length(ridge[3] - ridge[2]);
            auto const third_start = second_end - third_span;
            coordinates_first = {.x = back_v, .y = third_start};
            coordinates_second = {.x = front_v, .y = third_start};
            coordinates_third = {.x = front_v, .y = second_end};
            coordinates_fourth = {.x = back_v, .y = second_end};
            scope.batch.set_texture_coordinates(&coordinates_first, &coordinates_second, &coordinates_third, &coordinates_fourth);
            scope.batch.set_edges(false, is_last_segment, false, is_second_segment);
            scope.batch.append_quad_with_normals(&previous_ridge[3], &third_normal, &ridge[3], &third_normal, &ridge[2], &up,
                                                   &previous_ridge[2], &up, true);
            auto const fourth_span = engine::length(ridge[4] - ridge[3]);
            auto const fourth_start = third_start - fourth_span;
            coordinates_first = {.x = back_v, .y = fourth_start};
            coordinates_second = {.x = front_v, .y = fourth_start};
            coordinates_third = {.x = front_v, .y = third_start};
            coordinates_fourth = {.x = back_v, .y = third_start};
            scope.batch.set_texture_coordinates(&coordinates_first, &coordinates_second, &coordinates_third, &coordinates_fourth);
            scope.batch.set_edges(true, is_last_segment, false, is_second_segment);
            scope.batch.append_quad_with_normals(&previous_ridge[4], &fourth_normal, &ridge[4], &fourth_normal, &ridge[3],
                                                   &third_normal, &previous_ridge[3], &third_normal, true);
        }
        previous_ridge = ridge;
        if (index == 0 || segments_third == index) {
            auto* const fifth_node = build.node_at(points[4]);
            auto* const sixth_node = build.node_at(points[5]);
            auto* const seventh_node = build.node_at(points[6]);
            auto* const eighth_node = build.node_at(points[7]);
            build.beam_between(fifth_node, sixth_node, frame, BACK_BEAM_SIZE);
            build.beam_between(seventh_node, eighth_node, frame, BACK_BEAM_SIZE);
            if (pair != nullptr) {
                auto* const ninth_node = build.node_at(points[9]);
                auto* const tenth_node = build.node_at(points[10]);
                auto* const eleventh_node = build.node_at(points[11]);
                auto* const twelfth_node = build.node_at(points[12]);
                build.beam_between(ninth_node, tenth_node, frame, BACK_BEAM_SIZE);
                build.beam_between(eleventh_node, twelfth_node, frame, BACK_BEAM_SIZE);
            }
        }
        running_length = next_length;
    }
    engine::Matrix4x3rm<float> reference_frame;
    layout.segment_frame(reference_frame, 10, REFERENCE_SEGMENT_COUNT, false, true, 0.0);
    engine::Vector3<float> const reference_position = {
        .x = reference_frame.rows[0][3],
        .y = reference_frame.rows[1][3],
        .z = reference_frame.rows[2][3],
    };
    intern->build_roof_object(job_state, &reference_position);
    if (segment_count >= -2) {
        auto const doubled_segments = segments_third << 1;
        auto const roof_extent = static_cast<float>(half_width * 1.5);
        auto const bound = (doubled_segments > 0 ? doubled_segments : 0) | 1;
        std::int32_t odd_count = 0;
        for (std::int32_t odd_index = 0; odd_index != bound; ++odd_index) {
            if ((odd_index & 1) == 0) {
                continue;
            }
            auto const gap = layout.segment_frame(frame, odd_index, doubled_segments, true, true, 0.0);
            auto const left_edge = -static_cast<float>(gap * HALF + left_extent);
            auto const edge_height = station.y;
            auto const right_edge = static_cast<float>(gap * HALF + right_extent);
            engine::Vector3<float> const left_point = {.x = left_edge, .y = edge_height, .z = 0.0f};
            engine::Vector3<float> const apex_point = {.x = 0.0f, .y = edge_height, .z = 0.0f};
            engine::Vector3<float> const right_point = {.x = right_edge, .y = edge_height, .z = 0.0f};
            engine::Vector3<float> left_world;
            engine::Vector3<float> apex_world;
            engine::Vector3<float> right_world;
            engine::transform_point_matrix4x3rm_dispatched(frame, left_point, left_world);
            engine::transform_point_matrix4x3rm_dispatched(frame, apex_point, apex_world);
            engine::transform_point_matrix4x3rm_dispatched(frame, right_point, right_world);
            auto const high_offset = upper_edge - station.y;
            left_world.y = shifted_height(left_world.y, high_offset);
            apex_world.y = shifted_height(apex_world.y, high_offset);
            right_world.y = shifted_height(right_world.y, high_offset);
            layout.left_roof_edge = left_world;
            layout.roof_apex = apex_world;
            layout.right_roof_edge = right_world;
            layout.roof_set = true;
            auto const left_length = engine::length(layout.roof_apex - layout.left_roof_edge) + LENGTH_MARGIN;
            auto const right_length = engine::length(layout.right_roof_edge - layout.roof_apex) + LENGTH_MARGIN;
            auto const larger_length = right_length < left_length ? left_length : right_length;
            auto const scaled_larger = larger_length * EAVE_RATIO;
            auto const smaller_length = left_length < right_length ? left_length : right_length;
            auto const scaled_smaller = smaller_length * 0.82f;
            auto const limited_length = scaled_larger > scaled_smaller ? scaled_smaller : scaled_larger;
            auto const ridge_height = limited_length * 0.6667f;
            auto const reach = gap * HALF + half_width;
            auto const side_offset = reach > static_cast<double>(ridge_height) ? static_cast<float>(reach) : ridge_height;
            float extra = 0;
            auto const place = [&](float x, float* extra_result) {
                engine::Matrix4x3rm<float> piece_frame;
                layout.segment_frame(piece_frame, odd_index, doubled_segments, true, true, -0.0);
                engine::Vector3<float> const offset = {.x = x, .y = 0.0f, .z = 0.0f};
                engine::Vector3<float> position;
                engine::transform_point_matrix4x3rm_dispatched(piece_frame, offset, position);
                position.y = layout.roof_height(extra_result, x);
                return position;
            };
            auto const parity_kind = [&](bool odd_gives_three) {
                auto const odd = (odd_count & 1) != 0;
                return odd == odd_gives_three ? StationLampKind::light_only_with_shadows : StationLampKind::light_only;
            };
            auto position = place(-side_offset, &extra);
            intern->build_roof_support_object(job_state, supports, &position, StationLampKind::light_and_effect, extra * EAVE_RATIO, 0.0f);
            position = place(side_offset, &extra);
            intern->build_roof_support_object(job_state, supports, &position, StationLampKind::light_and_effect, extra * EAVE_RATIO, 0.0f);
            if (pair != nullptr) {
                position = place(0.0f, &extra);
                intern->build_roof_support_object(job_state, supports, &position, StationLampKind::light_and_effect, extra * EAVE_RATIO, 0.0f);
                auto const lower_purlin = ridge_height * -PURLIN_OFFSET;
                position = place(lower_purlin, nullptr);
                intern->build_roof_support_object(job_state, supports, &position, parity_kind(false), 0.0f, 0.0f);
                auto const upper_purlin = ridge_height * PURLIN_OFFSET;
                position = place(upper_purlin, nullptr);
                intern->build_roof_support_object(job_state, supports, &position, parity_kind(true), 0.0f, 0.0f);
            } else {
                position = place(0.0f, nullptr);
                intern->build_roof_support_object(job_state, supports, &position, parity_kind(false), 0.0f, roof_extent);
            }
            ++odd_count;
        }
    }
    scope.batch.flush();
}
}
