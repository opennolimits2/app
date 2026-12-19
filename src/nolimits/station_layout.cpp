#include "nolimits/station_layout.hpp"

#include "engine/allege.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_station.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_gate_extents.hpp"
#include "nolimits/station_overhangs.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/station_wall_graph.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_distance.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace nolimits {
double StationLayout::segment_frame(engine::Matrix4x3rm<float>& frame, std::int32_t segment, std::int32_t count, bool leveled, bool between_tracks,
                                    double offset) const {
    auto const distance = section->station_distance(section->section_range(), segment, count, offset);
    section->station_track_frame(leveled, distance, frame);
    if (!has_parallel_section) {
        return 0;
    }
    auto const* const parallel = parallel_section;
    SectionRange parallel_range;
    if (parallel != nullptr) {
        parallel_range = parallel->section_range();
    }
    auto const parallel_distance = parallel->station_distance(parallel_range, segment, count, offset);
    engine::Matrix4x3rm<float> parallel_frame;
    parallel->station_track_frame(leveled, parallel_distance, parallel_frame);
    engine::Vector3<float> const gap_vector = {
        .x = parallel_frame.rows[0][3] - frame.rows[0][3],
        .y = parallel_frame.rows[1][3] - frame.rows[1][3],
        .z = parallel_frame.rows[2][3] - frame.rows[2][3],
    };
    auto const gap = engine::length(gap_vector);
    if (between_tracks) {
        engine::GraphTools::slerp_frames(frame, frame, parallel_frame, 0.5f);
    }
    return static_cast<double>(gap);
}

std::int32_t StationLayout::rounded_segment_count(std::int32_t count) {
    if (static_cast<std::uint32_t>(count) + 2 < 5) {
        return 3;
    }
    return count / 3 * 3;
}

StationLayout::StationLayout(SectionOrSegment const* owner, StationPair const* station_pair) : section(owner), pair(station_pair) {
    auto const& station = owner->coaster->style->station;
    gate_x = station.gate_x;
    double_sided_entrance = station.double_sided_entrance;
    upper_width = station.upper_width;
    post_x = station.post_x;
    SectionOrSegment const* first = owner;
    SectionOrSegment const* second = owner;
    SectionOrSegment const* parallel = nullptr;
    auto pair_present = false;
    auto first_is_owner = false;
    auto second_is_owner = false;
    if (station_pair != nullptr) {
        first = static_cast<SectionOrSegment const*>(station_pair->first);
        second = static_cast<SectionOrSegment const*>(station_pair->second);
        parallel = first == owner ? second : first;
        pair_present = true;
        first_is_owner = first == owner;
        second_is_owner = second == owner;
    }
    first_section = first;
    second_section = second;
    parallel_section = parallel;
    has_parallel_section = pair_present;
    section_is_first = first_is_owner;
    section_is_second = second_is_owner;
    first_trace_length = first->track()->trace_length(TrackTrace::station_spline);
    second_trace_length = second->track()->trace_length(TrackTrace::station_spline);
    first_length = first->length(TrackTrace::station_spline);
    second_length = second->length(TrackTrace::station_spline);
    first_start = first->start_distance(TrackTrace::station_spline);
    second_start = second->start_distance(TrackTrace::station_spline);
    first_end = first->end_distance(TrackTrace::station_spline);
    second_end = second->end_distance(TrackTrace::station_spline);
    if (station_pair != nullptr) {
        segment_count = station_pair->segment_count;
        return;
    }
    segment_count = rounded_segment_count(nolimits::segment_count(SegmentRounding::nearest, owner->length(TrackTrace::station_spline), 1.0));
}

void StationLayout::fraction_frame(engine::Matrix4x3rm<float>& frame, float fraction, bool leveled) const {
    auto const trace_length = section->track()->trace_length(TrackTrace::station_spline);
    auto const start = section->start_distance(TrackTrace::station_spline);
    auto const scaled_fraction = static_cast<double>(fraction);
    auto const offset = section->length(TrackTrace::station_spline) * scaled_fraction;
    auto const distance = advance_track_position(section->track()->is_closed_circuit(), false, trace_length, start, offset);
    section->station_track_frame(leveled, distance, frame);
    if (!has_parallel_section) {
        return;
    }
    auto const* const parallel = parallel_section;
    double parallel_trace_length = 0;
    double parallel_start = 0;
    double parallel_length = 0;
    if (parallel != nullptr) {
        parallel_trace_length = parallel->track()->trace_length(TrackTrace::station_spline);
        parallel_start = parallel->start_distance(TrackTrace::station_spline);
        parallel_length = parallel->length(TrackTrace::station_spline);
    }
    auto const parallel_offset = parallel_length * scaled_fraction;
    auto const parallel_distance =
        advance_track_position(parallel->track()->is_closed_circuit(), false, parallel_trace_length, parallel_start, parallel_offset);
    engine::Matrix4x3rm<float> parallel_frame;
    parallel->station_track_frame(leveled, parallel_distance, parallel_frame);
    auto const delta_x = parallel_frame.rows[0][3] - frame.rows[0][3];
    auto const delta_y = parallel_frame.rows[1][3] - frame.rows[1][3];
    auto const delta_z = parallel_frame.rows[2][3] - frame.rows[2][3];
    auto const squared_y = delta_y * delta_y;
    auto const squared_sum = delta_x * delta_x + squared_y;
    auto const gap = std::sqrt(delta_z * delta_z + squared_sum);
    engine::GraphTools::slerp_frames(frame, frame, parallel_frame, 0.5f);
    auto const side = section == second_section ? 0.5f : -0.5f;
    frame.translate_locally(gap * side, 0.0f, 0.0f);
}

namespace {
constexpr std::int32_t CEILING_SEGMENT_DIVISOR = 3;

constexpr double POLE_OFFSET = 0.09144f;

constexpr double NEGATIVE_POLE_OFFSET = -0.09144f;

constexpr double RIM_OFFSET = -0.8f;

constexpr double CAP_OFFSET = 1.59144f;

constexpr double NEGATIVE_CAP_OFFSET = -1.59144f;

constexpr auto BEAM_DEPTH = 0.05f;

constexpr auto NEGATIVE_BEAM_DEPTH = -0.05f;

constexpr auto NARROW_PIECE_SIZE = 0.52f;

constexpr auto REGULAR_PIECE_SIZE = 1.5f;

constexpr auto WIDE_PIECE_SIZE = 2.25f;

constexpr auto MARGIN = 0.75;

constexpr auto MARGIN_FLOAT = 0.75f;

enum class WallCode {
    start_left_first = 1,
    start_left_second = 2,
    start_left_third = 3,
    start_right_first = 4,
    start_right_second = 5,
    start_right_third = 6,
    end_left_first = 7,
    end_left_second = 8,
    end_left_third = 9,
    end_right_first = 10,
    end_right_second = 11,
    end_right_third = 12,
    start_cap = 13,
    end_cap = 14,
};

using CodeTable = std::array<WallCode, 4>;

constexpr CodeTable LOW_CODES = {WallCode::start_left_second, WallCode::start_left_first, WallCode::end_left_second, WallCode::end_left_first};

constexpr CodeTable HIGH_CODES = {WallCode::start_right_second, WallCode::start_right_first, WallCode::end_right_second,
                                  WallCode::end_right_first};

constexpr CodeTable CAP_CODES = {WallCode::start_cap, WallCode::start_cap, WallCode::end_cap, WallCode::end_cap};

struct WallPoints {
    std::int32_t rail_left_start = 0;
    std::int32_t rail_left_end = 0;
    std::int32_t rail_right_start = 0;
    std::int32_t rail_right_end = 0;
    std::int32_t pole_left_start = 0;
    std::int32_t pole_left_end = 0;
    std::int32_t pole_right_start = 0;
    std::int32_t pole_right_end = 0;
    std::int32_t outer_left_start = 0;
    std::int32_t outer_left_end = 0;
    std::int32_t outer_right_start = 0;
    std::int32_t outer_right_end = 0;
    std::int32_t outer_pole_left_start = 0;
    std::int32_t outer_pole_left_end = 0;
    std::int32_t outer_pole_right_start = 0;
    std::int32_t outer_pole_right_end = 0;
    std::int32_t rim_left_start = 0;
    std::int32_t rim_left_end = 0;
    std::int32_t rim_right_start = 0;
    std::int32_t rim_right_end = 0;
    std::int32_t margin_left_start = 0;
    std::int32_t margin_left_end = 0;
    std::int32_t margin_right_start = 0;
    std::int32_t margin_right_end = 0;
    std::int32_t cap_left_start = 0;
    std::int32_t cap_left_end = 0;
    std::int32_t cap_right_start = 0;
    std::int32_t cap_right_end = 0;
    std::int32_t pair_start_left_pole = 0;
    std::int32_t pair_start_right_pole = 0;
    std::int32_t pair_end_left_pole = 0;
    std::int32_t pair_end_right_pole = 0;
};

struct WallFlags {
    bool start_left_first = false;
    bool start_left_second = false;
    bool start_left_third = false;
    bool start_right_first = false;
    bool start_right_second = false;
    bool start_right_third = false;
    bool end_left_first = false;
    bool end_left_second = false;
    bool end_left_third = false;
    bool end_right_first = false;
    bool end_right_second = false;
    bool end_right_third = false;
    bool start_cap = false;
    bool end_cap = false;
};

void remove_repeated_codes(std::vector<std::uint8_t>& codes) {
    for (auto count = codes.size(); count > 1; --count) {
        auto const last = codes[count - 1];
        for (std::size_t index = 0; index != count - 1; ++index) {
            if (codes[index] == last) {
                codes.erase(codes.begin() + static_cast<std::ptrdiff_t>(count - 1));
                break;
            }
        }
    }
}
}

std::vector<std::uint8_t> StationLayout::collect_wall_codes() const {
    auto const* const owner = as_section(section);
    auto const* const parallel = as_section(parallel_section);
    auto const double_sided = double_sided_entrance;
    auto const entrance_stairs = owner->settings.entrance_stairs;
    auto const exit_stairs = owner->settings.exit_stairs;
    auto const gates_disabled = owner->settings.gates_disabled;
    auto const switched = owner->settings.right_entrance;
    std::vector<std::uint8_t> codes;
    codes.reserve(6);
    auto const push_codes = [&codes](std::initializer_list<WallCode> values) {
        for (auto const value : values) {
            codes.push_back(static_cast<std::uint8_t>(value));
        }
    };
    auto const has_stairs = [](StationStairs option) {
        return option != StationStairs::none && option <= StationStairs::end_side;
    };
    auto const stairs_index = [](StationStairs option) {
        return static_cast<std::size_t>(option) - 1;
    };
    auto const stairs_at_end = [](StationStairs option) {
        return option == StationStairs::end_front || option == StationStairs::end_side;
    };
    auto const stairs_at_begin = [](StationStairs option) {
        return option == StationStairs::begin_front || option == StationStairs::begin_side;
    };
    auto const push_selected = [&](StationStairs option, CodeTable const& table) {
        if (!has_stairs(option)) {
            return;
        }
        codes.push_back(static_cast<std::uint8_t>(table[stairs_index(option)]));
    };
    auto const push_pair = [&](StationStairs option) {
        if (!has_stairs(option)) {
            return;
        }
        codes.push_back(static_cast<std::uint8_t>(HIGH_CODES[stairs_index(option)]));
        codes.push_back(static_cast<std::uint8_t>(LOW_CODES[stairs_index(option)]));
    };
    if (!has_parallel_section) {
        if (double_sided) {
            if (gates_disabled) {
                push_pair(exit_stairs);
                return codes;
            }
            if (stairs_at_end(exit_stairs)) {
                push_codes({WallCode::end_right_third, WallCode::end_left_third});
            } else if (stairs_at_begin(exit_stairs)) {
                push_codes({WallCode::start_right_third, WallCode::start_left_third});
            }
            push_pair(entrance_stairs);
            return codes;
        }
        if (gates_disabled) {
            push_selected(exit_stairs, switched ? LOW_CODES : HIGH_CODES);
            return codes;
        }
        push_selected(entrance_stairs, switched ? HIGH_CODES : LOW_CODES);
        push_selected(exit_stairs, switched ? LOW_CODES : HIGH_CODES);
        return codes;
    }
    if (double_sided) {
        if (stairs_at_end(exit_stairs)) {
            push_codes({WallCode::end_left_third, WallCode::end_cap});
        } else if (stairs_at_begin(exit_stairs)) {
            push_codes({WallCode::start_left_third, WallCode::start_cap});
        }
        if (!gates_disabled) {
            push_selected(entrance_stairs, LOW_CODES);
        }
        if (parallel == nullptr) {
            return codes;
        }
        auto const parallel_exit_stairs = parallel->settings.exit_stairs;
        if (stairs_at_end(parallel_exit_stairs)) {
            push_codes({WallCode::end_right_third, WallCode::end_cap});
        } else if (stairs_at_begin(parallel_exit_stairs)) {
            push_codes({WallCode::start_right_third, WallCode::start_cap});
        }
        if (!parallel->settings.gates_disabled) {
            push_selected(parallel->settings.entrance_stairs, HIGH_CODES);
        }
        return codes;
    }
    push_selected(exit_stairs, switched ? LOW_CODES : CAP_CODES);
    if (!gates_disabled) {
        push_selected(entrance_stairs, switched ? CAP_CODES : LOW_CODES);
    }
    if (parallel == nullptr) {
        return codes;
    }
    auto const parallel_switched = parallel->settings.right_entrance;
    push_selected(parallel->settings.exit_stairs, parallel_switched ? CAP_CODES : HIGH_CODES);
    if (!parallel->settings.gates_disabled) {
        push_selected(parallel->settings.entrance_stairs, parallel_switched ? HIGH_CODES : CAP_CODES);
    }
    return codes;
}

void StationLayout::build_floor_walls(StationGateExtents* extents, CreationMeshBuilder* builder) const {
    auto const* const owner = as_section(section);
    auto const* const parallel = as_section(parallel_section);
    auto* const coaster = const_cast<NLCoaster*>(owner->coaster);
    auto* const terrain = coaster->park->terrain.get();
    auto const* const style = coaster->style.get();
    if (has_parallel_section && section != first_section) {
        return;
    }
    auto codes = collect_wall_codes();
    remove_repeated_codes(codes);
    auto const points_have_posts = owner->settings.station_display != StationBuildingOption::full_building;
    auto const double_sided = double_sided_entrance;
    auto const no_fences = style->station.no_fences;
    engine::Matrix4x3rm<float> start_frame;
    engine::Matrix4x3rm<float> end_frame;
    auto const start_gap = segment_frame(start_frame, 0, segment_count, true, true, 0.0);
    auto const end_gap = segment_frame(end_frame, segment_count, segment_count, true, true, 0.0);
    auto start_left = start_frame;
    start_left.translate_locally(static_cast<float>(start_gap * -0.5), 0.0f, 0.0f);
    auto start_right = start_frame;
    start_right.translate_locally(static_cast<float>(start_gap * 0.5), 0.0f, 0.0f);
    auto end_left = end_frame;
    end_left.translate_locally(static_cast<float>(end_gap * -0.5), 0.0f, 0.0f);
    auto end_right = end_frame;
    end_right.translate_locally(static_cast<float>(end_gap * 0.5), 0.0f, 0.0f);
    auto const left = left_extent();
    auto const right = right_extent();
    auto const half_width = extents->half_width;
    WallGraph graph;
    auto const station_y = style->station.y;
    auto const left_x = -half_width;
    auto const right_x = half_width;
    auto const front_offset = static_cast<double>(extents->front_z);
    auto const rear_offset = static_cast<double>(-extents->rear_z);
    auto const add_point = [&](std::int32_t segment, std::int32_t count, bool leveled, double offset, double factor, float x, bool has_post) {
        engine::Matrix4x3rm<float> frame;
        auto const gap = segment_frame(frame, segment, count, leveled, true, offset);
        frame.translate_locally(static_cast<float>(gap * factor), 0.0f, 0.0f);
        return graph.add_point(transformed_point(frame, {.x = x, .y = station_y, .z = 0.0f}), has_post);
    };
    auto const add_start = [&](bool leveled, double offset, double factor, float x, bool has_post) {
        return add_point(0, segment_count, leveled, offset, factor, x, has_post);
    };
    auto const add_end = [&](bool leveled, double offset, double factor, float x, bool has_post) {
        return add_point(segment_count, segment_count, leveled, offset, factor, x, has_post);
    };
    WallPoints points;
    points.rail_left_start = add_start(true, front_offset, -0.5, left_x, true);
    points.rail_left_end = add_end(true, rear_offset, -0.5, left_x, true);
    points.rail_right_start = add_start(true, front_offset, 0.5, right_x, true);
    points.rail_right_end = add_end(true, rear_offset, 0.5, right_x, true);
    points.pole_left_start = add_start(true, POLE_OFFSET, -0.5, left_x, points_have_posts);
    points.pole_left_end = add_end(true, NEGATIVE_POLE_OFFSET, -0.5, left_x, points_have_posts);
    points.pole_right_start = add_start(true, POLE_OFFSET, 0.5, right_x, points_have_posts);
    points.pole_right_end = add_end(true, NEGATIVE_POLE_OFFSET, 0.5, right_x, points_have_posts);
    auto const outer_x = half_width + MARGIN_FLOAT;
    auto const outer_left_x = -MARGIN_FLOAT - outer_x;
    points.outer_left_start = add_start(true, front_offset, -0.5, outer_left_x, true);
    points.outer_left_end = add_end(true, rear_offset, -0.5, outer_left_x, true);
    auto const outer_right_x = outer_x + MARGIN_FLOAT;
    points.outer_right_start = add_start(true, front_offset, 0.5, outer_right_x, true);
    points.outer_right_end = add_end(true, rear_offset, 0.5, outer_right_x, true);
    points.outer_pole_left_start = add_start(true, POLE_OFFSET, -0.5, outer_left_x, true);
    points.outer_pole_left_end = add_end(true, NEGATIVE_POLE_OFFSET, -0.5, outer_left_x, true);
    points.outer_pole_right_start = add_start(true, POLE_OFFSET, 0.5, outer_right_x, true);
    points.outer_pole_right_end = add_end(true, NEGATIVE_POLE_OFFSET, 0.5, outer_right_x, true);
    auto const rim_left_value = static_cast<float>(left + RIM_OFFSET);
    auto const rim_left_x = MARGIN_FLOAT - rim_left_value;
    points.rim_left_start = add_start(true, POLE_OFFSET, -0.5, rim_left_x, true);
    points.rim_left_end = add_end(true, NEGATIVE_POLE_OFFSET, -0.5, rim_left_x, true);
    auto const rim_right_value = static_cast<float>(right + RIM_OFFSET);
    auto const rim_right_x = rim_right_value + -MARGIN_FLOAT;
    points.rim_right_start = add_start(true, POLE_OFFSET, 0.5, rim_right_x, true);
    points.rim_right_end = add_end(true, NEGATIVE_POLE_OFFSET, 0.5, rim_right_x, true);
    auto const margin_left_x = static_cast<float>(POLE_OFFSET - left);
    points.margin_left_start = add_start(true, POLE_OFFSET, -0.5, margin_left_x, points_have_posts);
    points.margin_left_end = add_end(true, NEGATIVE_POLE_OFFSET, -0.5, margin_left_x, points_have_posts);
    auto const margin_right_x = static_cast<float>(right + NEGATIVE_POLE_OFFSET);
    points.margin_right_start = add_start(true, POLE_OFFSET, 0.5, margin_right_x, points_have_posts);
    points.margin_right_end = add_end(true, NEGATIVE_POLE_OFFSET, 0.5, margin_right_x, points_have_posts);
    points.cap_left_start = add_start(false, CAP_OFFSET, -0.5, margin_left_x, true);
    points.cap_left_end = add_end(false, NEGATIVE_CAP_OFFSET, -0.5, margin_left_x, true);
    points.cap_right_start = add_start(false, CAP_OFFSET, 0.5, margin_right_x, true);
    points.cap_right_end = add_end(false, NEGATIVE_CAP_OFFSET, 0.5, margin_right_x, true);
    if (pair != nullptr) {
        auto const first = add_start(true, front_offset, 0.5, left_x, true);
        points.pair_start_left_pole = add_start(true, POLE_OFFSET, 0.5, left_x, points_have_posts);
        auto const second = add_start(true, front_offset, -0.5, right_x, true);
        points.pair_start_right_pole = add_start(true, POLE_OFFSET, -0.5, right_x, points_have_posts);
        auto const third = add_end(true, rear_offset, 0.5, left_x, true);
        points.pair_end_left_pole = add_end(true, NEGATIVE_POLE_OFFSET, 0.5, left_x, points_have_posts);
        auto const fourth = add_end(true, rear_offset, -0.5, right_x, true);
        points.pair_end_right_pole = add_end(true, NEGATIVE_POLE_OFFSET, -0.5, right_x, points_have_posts);
        graph.add_edge(first, points.pair_start_left_pole);
        graph.add_edge(second, points.pair_start_right_pole);
        graph.add_edge(points.pair_end_left_pole, third);
        graph.add_edge(fourth, points.pair_end_right_pole);
    } else {
        points.pair_start_left_pole = -1;
        points.pair_start_right_pole = -1;
        points.pair_end_left_pole = -1;
        points.pair_end_right_pole = -1;
    }
    auto const ceiling_count = segment_count / CEILING_SEGMENT_DIVISOR;
    ASSERT(segment_count == ceiling_count * CEILING_SEGMENT_DIVISOR);
    std::vector<std::int32_t> left_points;
    std::vector<std::int32_t> right_points;
    if (segment_count >= -2) {
        for (std::int32_t index = 0;; ++index) {
            auto const left_ceiling_x = static_cast<float>(POLE_OFFSET - left);
            auto const right_ceiling_x = static_cast<float>(right + NEGATIVE_POLE_OFFSET);
            float end_offset = 0.0f;
            if (index == 0) {
                end_offset = -0.09144f;
            } else if (index == ceiling_count) {
                end_offset = 0.09144f;
            }
            auto const offset = static_cast<double>(-end_offset);
            engine::Matrix4x3rm<float> frame;
            auto const left_gap = segment_frame(frame, index, ceiling_count, true, true, offset);
            frame.translate_locally(static_cast<float>(left_gap * -0.5), 0.0f, 0.0f);
            auto const left_position = transformed_point(frame, {.x = left_ceiling_x, .y = station_y, .z = 0.0f});
            auto const right_gap = segment_frame(frame, index, ceiling_count, true, true, offset);
            frame.translate_locally(static_cast<float>(right_gap * 0.5), 0.0f, 0.0f);
            auto const right_position = transformed_point(frame, {.x = right_ceiling_x, .y = station_y, .z = 0.0f});
            left_points.push_back(graph.add_point(left_position, points_have_posts));
            right_points.push_back(graph.add_point(right_position, points_have_posts));
            if (index == ceiling_count) {
                break;
            }
        }
    }
    auto const add_interior_edges = [&](std::vector<std::int32_t> const& chain) {
        for (std::int64_t index = 0; index < static_cast<std::int64_t>(chain.size()) - 3; ++index) {
            graph.add_edge(chain[static_cast<std::size_t>(index) + 1], chain[static_cast<std::size_t>(index) + 2]);
        }
    };
    add_interior_edges(left_points);
    add_interior_edges(right_points);
    WallFlags flags;
    auto const outer_pole_x = outer_x;
    auto const state_y = style->station.y - 0.002f;
    auto const thickness = extents->thickness;
    auto const beam_left_x = -static_cast<float>(left + MARGIN);
    auto const rim_inner_left_x = -rim_left_value;
    auto const outer_inner_x = -outer_x;
    auto const beam_right_x = static_cast<float>(right + MARGIN);
    auto const emit = [&](engine::Matrix4x3rm<float> const& frame, engine::Vector3<float> const& local, bool flipped, float first_size, float second_size) {
        auto const position = transformed_point(frame, local);
        auto const side = frame.rows[0][2];
        auto const forward = frame.rows[2][2];
        auto const length = std::sqrt(side * side + 0.0f * 0.0f + forward * forward);
        engine::Vector3<float> normal;
        if (!(length < 0x1p-22f)) {
            auto const inverse = 1.0f / length;
            normal = {.x = (flipped ? -side : side) * inverse, .y = 0.0f * inverse, .z = (flipped ? -forward : forward) * inverse};
        }
        engine::Vector3<float> const origin = {.x = frame.rows[0][3], .y = frame.rows[1][3], .z = frame.rows[2][3]};
        WallPieceIndices result;
        build_wall_piece(terrain, &origin, &position, &normal, builder, extents, &graph, &result, first_size, second_size);
        return result.indices;
    };
    for (auto const code : codes) {
        switch (static_cast<WallCode>(code)) {
        case WallCode::start_left_first: {
            auto const piece = emit(start_left, {.x = beam_left_x, .y = state_y, .z = NEGATIVE_BEAM_DEPTH}, true, REGULAR_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_left_start, piece[0]);
            graph.add_edge(piece[0], piece[2]);
            graph.add_edge(piece[2], piece[4]);
            flags.start_left_first = true;
            break;
        }
        case WallCode::start_left_second: {
            auto const piece = emit(start_left, {.x = rim_inner_left_x, .y = state_y, .z = -thickness}, false, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_left_start, piece[3]);
            graph.add_edge(points.rim_left_start, piece[2]);
            graph.add_edge(piece[3], piece[5]);
            graph.add_edge(piece[2], piece[4]);
            flags.start_left_second = true;
            break;
        }
        case WallCode::start_left_third: {
            auto const piece = emit(start_left, {.x = outer_inner_x, .y = state_y, .z = -thickness}, false, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.pole_left_start, piece[2]);
            graph.add_edge(piece[2], piece[4]);
            graph.add_edge(points.outer_pole_left_start, piece[3]);
            graph.add_edge(piece[3], piece[5]);
            flags.start_left_third = true;
            break;
        }
        case WallCode::start_right_first: {
            auto const piece = emit(start_right, {.x = beam_right_x, .y = state_y, .z = NEGATIVE_BEAM_DEPTH}, true, REGULAR_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_right_start, piece[1]);
            graph.add_edge(piece[1], piece[3]);
            graph.add_edge(piece[3], piece[5]);
            flags.start_right_first = true;
            break;
        }
        case WallCode::start_right_second: {
            auto const piece = emit(start_right,
                                    {.x = static_cast<float>(right + RIM_OFFSET), .y = state_y, .z = -thickness}, false, NARROW_PIECE_SIZE,
                                    REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_right_start, piece[2]);
            graph.add_edge(points.rim_right_start, piece[3]);
            graph.add_edge(piece[2], piece[4]);
            graph.add_edge(piece[3], piece[5]);
            flags.start_right_second = true;
            break;
        }
        case WallCode::start_right_third: {
            auto const piece = emit(start_right, {.x = outer_pole_x, .y = state_y, .z = -thickness}, false, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.pole_right_start, piece[3]);
            graph.add_edge(piece[3], piece[5]);
            graph.add_edge(points.outer_pole_right_start, piece[2]);
            graph.add_edge(piece[2], piece[4]);
            flags.start_right_third = true;
            break;
        }
        case WallCode::end_left_first: {
            auto const piece = emit(end_left, {.x = beam_left_x, .y = state_y, .z = BEAM_DEPTH}, false, REGULAR_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_left_end, piece[1]);
            graph.add_edge(piece[1], piece[3]);
            graph.add_edge(piece[3], piece[5]);
            flags.end_left_first = true;
            break;
        }
        case WallCode::end_left_second: {
            auto const piece = emit(end_left, {.x = rim_inner_left_x, .y = state_y, .z = thickness}, true, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_left_end, piece[2]);
            graph.add_edge(points.rim_left_end, piece[3]);
            graph.add_edge(piece[3], piece[5]);
            graph.add_edge(piece[2], piece[4]);
            flags.end_left_second = true;
            break;
        }
        case WallCode::end_left_third: {
            auto const piece = emit(end_left, {.x = outer_inner_x, .y = state_y, .z = thickness}, true, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.pole_left_end, piece[3]);
            graph.add_edge(piece[3], piece[5]);
            graph.add_edge(points.outer_pole_left_end, piece[2]);
            graph.add_edge(piece[2], piece[4]);
            flags.end_left_third = true;
            break;
        }
        case WallCode::end_right_first: {
            auto const piece = emit(end_right, {.x = beam_right_x, .y = state_y, .z = BEAM_DEPTH}, false, REGULAR_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_right_end, piece[0]);
            graph.add_edge(piece[0], piece[2]);
            graph.add_edge(piece[2], piece[4]);
            flags.end_right_first = true;
            break;
        }
        case WallCode::end_right_second: {
            auto const piece = emit(end_right,
                                    {.x = static_cast<float>(right + RIM_OFFSET), .y = state_y, .z = thickness}, true, NARROW_PIECE_SIZE,
                                    REGULAR_PIECE_SIZE);
            graph.add_edge(points.margin_right_end, piece[3]);
            graph.add_edge(points.rim_right_end, piece[2]);
            graph.add_edge(piece[3], piece[5]);
            graph.add_edge(piece[2], piece[4]);
            flags.end_right_second = true;
            break;
        }
        case WallCode::end_right_third: {
            auto const piece = emit(end_right, {.x = outer_pole_x, .y = state_y, .z = thickness}, true, NARROW_PIECE_SIZE, REGULAR_PIECE_SIZE);
            graph.add_edge(points.pole_right_end, piece[2]);
            graph.add_edge(piece[2], piece[4]);
            graph.add_edge(points.outer_pole_right_end, piece[3]);
            graph.add_edge(piece[3], piece[5]);
            flags.end_right_third = true;
            break;
        }
        case WallCode::start_cap: {
            auto const cap_z = -0.09144f - extents->thickness;
            auto const piece = emit(start_frame, {.x = 0.0f, .y = state_y, .z = cap_z}, false, NARROW_PIECE_SIZE, WIDE_PIECE_SIZE);
            if (pair != nullptr) {
                graph.add_edge(points.pair_start_left_pole, piece[0]);
                graph.add_edge(points.pair_start_right_pole, piece[1]);
            }
            graph.add_edge(piece[0], piece[2]);
            graph.add_edge(piece[1], piece[3]);
            graph.add_edge(piece[2], piece[4]);
            graph.add_edge(piece[3], piece[5]);
            flags.start_cap = true;
            break;
        }
        case WallCode::end_cap: {
            auto const cap_z = extents->thickness + 0.09144f;
            auto const piece = emit(end_frame, {.x = 0.0f, .y = state_y, .z = cap_z}, true, NARROW_PIECE_SIZE, WIDE_PIECE_SIZE);
            if (pair != nullptr) {
                graph.add_edge(points.pair_end_right_pole, piece[0]);
                graph.add_edge(points.pair_end_left_pole, piece[1]);
            }
            graph.add_edge(piece[0], piece[2]);
            graph.add_edge(piece[1], piece[3]);
            graph.add_edge(piece[2], piece[4]);
            graph.add_edge(piece[3], piece[5]);
            flags.end_cap = true;
            break;
        }
        default:
            break;
        }
    }
    if (pair != nullptr) {
        if (!flags.end_cap) {
            graph.add_edge(points.pair_end_right_pole, points.pair_end_left_pole);
        }
        if (!flags.start_cap) {
            graph.add_edge(points.pair_start_left_pole, points.pair_start_right_pole);
        }
    }
    auto const left_count = left_points.size();
    if (left_count > 2) {
        graph.add_edge(flags.start_left_first ? points.cap_left_start : points.margin_left_start, left_points[1]);
        graph.add_edge(flags.end_left_first ? points.cap_left_end : points.margin_left_end, left_points[left_count - 2]);
    } else if (left_count == 2) {
        if (flags.start_left_first || flags.end_left_first) {
            auto const second = flags.start_left_first ? points.margin_left_end : points.margin_left_start;
            auto const first = flags.start_left_first ? points.cap_left_start : points.cap_left_end;
            graph.add_edge(first, second);
        } else {
            graph.add_edge(points.margin_left_start, points.margin_left_end);
        }
    }
    auto const walls_closed = double_sided || (!owner->settings.right_entrance &&!owner->settings.gates_disabled);
    auto const start_left_target = flags.start_left_second ? points.rim_left_start : points.margin_left_start;
    if (flags.start_left_third) {
        if (!no_fences) {
            graph.add_edge(points.outer_left_start, points.outer_pole_left_start);
        }
        graph.add_edge(points.outer_pole_left_start, start_left_target);
    } else if (walls_closed) {
        if (!no_fences) {
            graph.add_edge(points.outer_left_start, points.outer_pole_left_start);
        }
        graph.add_edge(points.pole_left_start, points.outer_pole_left_start);
        graph.add_edge(points.outer_pole_left_start, start_left_target);
    } else {
        if (!no_fences) {
            graph.add_edge(points.rail_left_start, points.pole_left_start);
        }
        graph.add_edge(points.pole_left_start, start_left_target);
    }
    auto const end_left_target = flags.end_left_second ? points.rim_left_end : points.margin_left_end;
    auto end_left_pole = points.outer_pole_left_end;
    if (flags.end_left_third) {
        if (!no_fences) {
            graph.add_edge(points.outer_left_end, end_left_pole);
        }
    } else if (walls_closed) {
        if (!no_fences) {
            graph.add_edge(points.outer_left_end, end_left_pole);
        }
        graph.add_edge(points.pole_left_end, end_left_pole);
    } else {
        if (!no_fences) {
            graph.add_edge(points.rail_left_end, points.pole_left_end);
        }
        end_left_pole = points.pole_left_end;
    }
    graph.add_edge(end_left_pole, end_left_target);
    auto const right_count = right_points.size();
    if (right_count > 2) {
        graph.add_edge(flags.start_right_first ? points.cap_right_start : points.margin_right_start, right_points[1]);
        graph.add_edge(flags.end_right_first ? points.cap_right_end : points.margin_right_end, right_points[right_count - 2]);
    } else if (right_count == 2) {
        if (flags.start_right_first) {
            graph.add_edge(points.cap_right_start, points.margin_right_end);
        } else {
            auto const first = flags.end_right_first ? points.cap_right_end : points.margin_right_start;
            auto const second = flags.end_right_first ? points.margin_right_start : points.margin_right_end;
            graph.add_edge(first, second);
        }
    }
    auto const* const reference = parallel != nullptr ? parallel : owner;
    auto const reference_closed = double_sided || (reference->settings.right_entrance &&!reference->settings.gates_disabled);
    auto const start_right_target = flags.start_right_second ? points.rim_right_start : points.margin_right_start;
    auto start_right_pole = points.outer_pole_right_start;
    if (flags.start_right_third) {
        if (!no_fences) {
            graph.add_edge(points.outer_right_start, start_right_pole);
        }
    } else if (reference_closed) {
        if (!no_fences) {
            graph.add_edge(points.outer_right_start, start_right_pole);
        }
        graph.add_edge(points.pole_right_start, start_right_pole);
    } else {
        if (!no_fences) {
            graph.add_edge(points.rail_right_start, points.pole_right_start);
        }
        start_right_pole = points.pole_right_start;
    }
    graph.add_edge(start_right_pole, start_right_target);
    auto const end_right_target = flags.end_right_second ? points.rim_right_end : points.margin_right_end;
    auto end_right_pole = points.outer_pole_right_end;
    if (flags.end_right_third) {
        if (!no_fences) {
            graph.add_edge(points.outer_right_end, end_right_pole);
        }
    } else if (reference_closed) {
        if (!no_fences) {
            graph.add_edge(points.outer_right_end, end_right_pole);
        }
        graph.add_edge(points.pole_right_end, end_right_pole);
    } else {
        if (!no_fences) {
            graph.add_edge(points.rail_right_end, points.pole_right_end);
        }
        end_right_pole = points.pole_right_end;
    }
    graph.add_edge(end_right_pole, end_right_target);
    graph.subdivide_edges(1.5f);
    coaster->supports->build_wall_supports(&graph, owner->settings.station_colors[1].channels);
}

namespace {
constexpr auto LENGTH_MARGIN = 0.5f;

constexpr auto EAVE_RATIO = 0.8f;
}

float StationLayout::roof_height(float* extra, float x) const {
    if (!roof_set) {
        engine::throw_runtime_exception("Roof not set");
    }
    auto const falling_slope = [](float apex_height, float eave_height, float distance, float range) {
        auto const fraction = distance / range;
        auto const complement = 1.0f - fraction;
        auto const lowered = eave_height * fraction;
        return apex_height * complement + lowered;
    };
    auto const rising_slope = [](float raised, float apex_height, float fraction) {
        auto const complement = 1.0f - fraction;
        auto const lifted = fraction * apex_height;
        return raised * complement + lifted;
    };
    auto const& right = right_roof_edge;
    auto const& apex = roof_apex;
    auto const& left = left_roof_edge;
    auto const left_length = engine::length(apex - left) + LENGTH_MARGIN;
    auto const right_length = engine::length(right - apex) + LENGTH_MARGIN;
    auto const larger_length = right_length < left_length ? left_length : right_length;
    auto const scaled_larger = larger_length * EAVE_RATIO;
    auto const smaller_length = left_length < right_length ? left_length : right_length;
    auto const scaled_smaller = smaller_length * 0.82f;
    auto const base_length = scaled_larger > scaled_smaller ? scaled_smaller : scaled_larger;
    auto const lower_edge = right.y < apex.y ? right.y : apex.y;
    auto const eave_height = lower_edge < left.y ? lower_edge : left.y;
    float result;
    if (-left_length > x) {
        result = eave_height;
    } else {
        auto const reach = std::min(base_length * EAVE_RATIO, 5.0f);
        auto const span = base_length * 0.6667f;
        auto const apex_height = reach * 0.3333f + eave_height;
        if (-span > x) {
            auto const negated = -x;
            result = falling_slope(apex_height, eave_height, negated - span, left_length - span);
        } else {
            auto const raised = eave_height + reach;
            if (x < 0.0f) {
                result = rising_slope(raised, apex_height, -x / span);
            } else if (span > x) {
                result = rising_slope(raised, apex_height, x / span);
            } else if (!(right_length > x)) {
                result = eave_height;
            } else {
                result = falling_slope(apex_height, eave_height, x - span, right_length - span);
            }
        }
    }
    if (extra != nullptr) {
        *extra = std::max(result - eave_height, 0.0f);
    }
    return result;
}

double StationLayout::span() const {
    auto const side_limit = gate_x < post_x ? post_x : gate_x;
    return upper_width * 0.5 + side_limit;
}

double StationLayout::left_extent() const {
    auto const* const owner = static_cast<NLSection const*>(section);
    auto const* const parallel = static_cast<NLSection const*>(parallel_section);
    auto const double_sided = double_sided_entrance;
    double overhang;
    if (!has_parallel_section || section == first_section) {
        auto const switched = owner->settings.right_entrance;
        auto const gates_disabled = owner->settings.gates_disabled;
        if (!switched) {
            if (double_sided) {
                overhang = WIDE_OVERHANG;
            } else {
                overhang = gates_disabled ? NARROW_OVERHANG : WIDE_OVERHANG;
            }
        } else {
            if (double_sided) {
                overhang = WIDE_OVERHANG;
            } else {
                overhang = gates_disabled ? WIDE_OVERHANG : NARROW_OVERHANG;
            }
        }
    } else if (parallel == nullptr) {
        overhang = WIDE_OVERHANG;
    } else if (parallel->settings.right_entrance && !double_sided) {
        overhang = parallel->settings.gates_disabled ? WIDE_OVERHANG : NARROW_OVERHANG;
    } else {
        overhang = parallel->settings.gates_disabled ? NARROW_OVERHANG : WIDE_OVERHANG;
    }
    return overhang + span();
}

double StationLayout::right_extent() const {
    auto const* const owner = static_cast<NLSection const*>(section);
    auto const* const parallel = static_cast<NLSection const*>(parallel_section);
    auto const double_sided = double_sided_entrance;
    double overhang;
    if (!has_parallel_section || section == second_section) {
        auto const switched = owner->settings.right_entrance;
        auto const gates_disabled = owner->settings.gates_disabled;
        if (!switched) {
            if (double_sided) {
                overhang = WIDE_OVERHANG;
            } else {
                overhang = gates_disabled ? WIDE_OVERHANG : NARROW_OVERHANG;
            }
        } else {
            if (double_sided) {
                overhang = WIDE_OVERHANG;
            } else {
                overhang = gates_disabled ? NARROW_OVERHANG : WIDE_OVERHANG;
            }
        }
    } else if (parallel == nullptr) {
        overhang = double_sided ? WIDE_OVERHANG : NARROW_OVERHANG;
    } else if (!parallel->settings.right_entrance && !double_sided) {
        overhang = parallel->settings.gates_disabled ? WIDE_OVERHANG : NARROW_OVERHANG;
    } else {
        overhang = parallel->settings.gates_disabled ? NARROW_OVERHANG : WIDE_OVERHANG;
    }
    return overhang + span();
}
}
