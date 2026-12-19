#include "nolimits/base_track.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "nolimits/arc_length_less.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/message_log.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/vertex_span_position_less.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

struct RollInfo {
    double position = 0;
    double angle = 0;
    bool vertical = false;
};

constexpr auto MINIMUM_ROLL_POINT_SPACING = 0x1.1eb851eb851ebp-3;
constexpr auto KNOT_SPACING = 0x1p-9;

TrackPoint* track_point_at(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, std::int32_t index) {
    auto const point_index = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    ASSERT_VECTOR_INDEX(point_index, track_points.size());
    return track_points[point_index].get();
}

double arc_length_at(std::vector<StepPoint> const& step_points, StepCoord coord) {
    auto const count = static_cast<std::int32_t>(step_points.size());
    if (count < 2) {
        return 0;
    }
    auto const base = coord.floor();
    if (base < 0) {
        return 0;
    }
    if (static_cast<std::uint32_t>(base) >= static_cast<std::uint32_t>(count - 1)) {
        return step_points[static_cast<std::size_t>(count - 1)].cumulative_arc_length;
    }
    auto const fraction = coord.fraction();
    auto const& from = step_points[static_cast<std::size_t>(base)];
    auto const& to = step_points[static_cast<std::size_t>(base) + 1];
    return from.cumulative_arc_length * (1 - fraction) + fraction * to.cumulative_arc_length;
}

}

namespace {

void apply_roll(engine::Quaternion<double>& orientation, double roll) {
    auto const half_angle = roll * -0.5;
    auto const half_sine = std::sin(half_angle);
    auto const half_cosine = std::cos(half_angle);
    engine::Quaternion<double> const rotation = {.x = half_sine * 0.0, .y = half_sine * 0.0, .z = -half_sine, .w = half_cosine};
    orientation = orientation.product(rotation);
    orientation.normalize();
}

void keep_hemisphere(engine::Quaternion<double>& orientation, engine::Quaternion<double>& previous) {
    if (engine::dot(previous, orientation) < 0) {
        orientation = {.x = -orientation.x, .y = -orientation.y, .z = -orientation.z, .w = -orientation.w};
    }
    previous = orientation;
}

bool same_offset(engine::Vector2<double> const& left, engine::Vector2<double> const& right) {
    return left.x == right.x && left.y == right.y;
}

}

void CustomTrack::build_four_dimensional_parameters() {
    auto const step_point_count = step_points.size();
    ASSERT(step_point_count < INT32_MAX - 1);
    auto const step_count = static_cast<std::int32_t>(step_point_count);
    if (step_count == 0) {
        return;
    }
    auto const track_point_count = static_cast<std::int32_t>(track_points.size());
    sorted_track_points.clear();
    sorted_track_points.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(track_point_count)));
    for (auto index = 0; index < track_point_count; ++index) {
        auto* parameter_point = track_point_at(track_points, index)->as_four_dimensional_parameter_point();
        if (parameter_point == nullptr || parameter_point->ignored) {
            continue;
        }
        sorted_track_points.push_back(parameter_point);
    }
    std::sort(sorted_track_points.begin(), sorted_track_points.end(), VertexSpanPositionLess{});
    std::vector<FourDimensionalKey> keys(sorted_track_points.size() + 2);
    auto const default_parameter = owner_coaster != nullptr ? owner_coaster->default_four_dimensional_parameter : 0.0;
    auto const end_arc_length = arc_length_at(step_points, {.value = static_cast<double>(step_count - 1)});
    std::int32_t key_count = 0;
    auto const bounded = !closed_circuit || sorted_track_points.empty();
    if (bounded) {
        keys[static_cast<std::size_t>(key_count++)] = {.arc_length = 0, .parameter = default_parameter};
    }
    for (auto* track_point : sorted_track_points) {
        auto const* parameter_point = static_cast<NL4DParameterPoint const*>(track_point);
        auto const arc_length = arc_length_at(step_points, this->step_coord_from_vertex_span_position(track_point->vertex_span_position));
        keys[static_cast<std::size_t>(key_count++)] = {.arc_length = arc_length, .parameter = parameter_point->parameter};
    }
    if (bounded) {
        keys[static_cast<std::size_t>(key_count++)] = {.arc_length = end_arc_length, .parameter = default_parameter};
    }
    auto* const first_key = keys.data();
    auto* const end_key = first_key + key_count;
    std::sort(first_key, end_key, ArcLengthLess{});
    if (step_count < 1) {
        return;
    }
    auto const step_total = static_cast<std::size_t>(static_cast<std::uint32_t>(step_count));
    if (key_count - 1 == 0) {
        auto const parameter = first_key->parameter;
        for (std::size_t index = 0; index < step_total; ++index) {
            step_points[index].four_dimensional_parameter = parameter;
        }
        return;
    }
    auto blend = [](FourDimensionalKey const& from, FourDimensionalKey const& to, double offset, double span) {
        if (!(span >= 0x1p-22)) {
            return to.parameter;
        }
        auto const fade = engine::Spline::fade_quintic_with_clamp(offset / span);
        return from.parameter * (1 - fade) + to.parameter * fade;
    };
    for (std::size_t index = 0; index < step_total; ++index) {
        auto const arc_length = arc_length_at(step_points, {.value = static_cast<double>(static_cast<std::int32_t>(index))});
        auto const* found = std::lower_bound(first_key, end_key, arc_length,
                                             [](FourDimensionalKey const& key, double value) { return key.arc_length < value; });
        auto const found_index = static_cast<std::int32_t>(found - first_key);
        auto parameter = 0.0;
        if (found_index < key_count && found_index != 0) {
            auto const& before = keys[static_cast<std::size_t>(found_index - 1)];
            auto const& after = keys[static_cast<std::size_t>(found_index)];
            parameter = blend(before, after, arc_length - before.arc_length, after.arc_length - before.arc_length);
        } else if (closed_circuit && key_count - 1 != 0) {
            auto const total_arc_length = step_points.empty() ? 0.0 : step_points.back().cumulative_arc_length;
            auto const& last = keys[static_cast<std::size_t>(key_count - 1)];
            auto const& first = keys[0];
            auto const tail = total_arc_length - last.arc_length;
            auto const span = first.arc_length + tail;
            auto const offset = arc_length + (!(arc_length >= last.arc_length) ? tail : -last.arc_length);
            parameter = blend(last, first, offset, span);
        } else {
            auto const take_index = found_index >= key_count && !closed_circuit ? key_count - 1 : 0;
            parameter = keys[static_cast<std::size_t>(take_index)].parameter;
        }
        step_points[index].four_dimensional_parameter = parameter;
    }
}

void CustomTrack::build_roll() {
    auto const step_point_count = step_points.size();
    auto const last_step_index = static_cast<std::int32_t>(step_point_count) - 1;
    if (static_cast<std::int32_t>(step_point_count) < 1) {
        return;
    }
    auto const track_point_count = static_cast<std::int32_t>(track_points.size());
    sorted_track_points.clear();
    sorted_track_points.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(track_point_count)));
    for (auto index = 0; index < track_point_count; ++index) {
        auto* roll_point = track_point_at(track_points, index)->as_roll_point();
        if (roll_point == nullptr || roll_point->ignored) {
            continue;
        }
        sorted_track_points.push_back(roll_point);
    }
    std::sort(sorted_track_points.begin(), sorted_track_points.end(), VertexSpanPositionLess{});
    auto const roll_info_capacity = sorted_track_points.size() * 2 + 4;
    std::vector<RollInfo> roll_infos(roll_info_capacity);
    auto start_angle = 0.0;
    auto start_vertical = false;
    if (previous_special_track != nullptr) {
        auto const roll = roll_angle(
            previous_special_track->connection_frame(previous_special_track->next_connections, previous_connection_index),
            VerticalTolerance::degrees_45);
        start_angle = roll.angle;
        start_vertical = roll.vertical;
    } else {
        start_angle = engine::radians(start_roll_point->angle_in_degrees);
        start_vertical = start_roll_point->vertical;
    }
    auto end_angle = start_angle;
    auto end_vertical = start_vertical;
    if (next_special_track != nullptr) {
        auto const roll = roll_angle(
            next_special_track->connection_frame(next_special_track->previous_connections, next_connection_index), VerticalTolerance::degrees_45);
        end_angle = roll.angle;
        end_vertical = roll.vertical;
    } else if (!closed_circuit) {
        end_angle = engine::radians(end_roll_point->angle_in_degrees);
        end_vertical = end_roll_point->vertical;
    }
    std::int32_t roll_info_count = 0;
    auto add_roll_info = [&](double position, double angle, bool vertical, bool strict) {
        roll_infos[static_cast<std::size_t>(roll_info_count)] = {.position = position, .angle = angle, .vertical = vertical};
        ++roll_info_count;
        if (strict) {
            roll_infos[static_cast<std::size_t>(roll_info_count)] = {.position = position, .angle = angle, .vertical = vertical};
            ++roll_info_count;
        }
    };
    add_roll_info(0, start_angle, start_vertical, start_roll_point->strict);
    auto const last_arc_length = step_points.empty() ? 0.0 : step_points.back().cumulative_arc_length;
    auto const last_step = static_cast<double>(last_step_index);
    auto previous_arc_length = 0.0;
    for (auto* track_point : sorted_track_points) {
        auto const* roll_point = static_cast<RollPoint const*>(track_point);
        auto const coord = this->step_coord_from_vertex_span_position(track_point->vertex_span_position);
        auto const arc_length = arc_length_at(step_points, coord);
        auto within_track = true;
        if (!closed_circuit) {
            within_track = !(arc_length <= MINIMUM_ROLL_POINT_SPACING) && !(arc_length + -MINIMUM_ROLL_POINT_SPACING >= last_arc_length);
        }
        auto const spaced = !(std::fabs(arc_length - previous_arc_length) <= MINIMUM_ROLL_POINT_SPACING);
        if (!spaced || !within_track) {
            continue;
        }
        auto position = coord.value < last_step ? coord.value : last_step;
        if (!(coord.value > 0)) {
            position = 0;
        }
        add_roll_info(position, engine::radians(roll_point->angle_in_degrees), roll_point->vertical, roll_point->strict);
        previous_arc_length = arc_length;
    }
    add_roll_info(last_step, end_angle, end_vertical, end_roll_point->strict);
    ASSERT(roll_info_count - 1 > 0);
    ASSERT(roll_info_capacity >= static_cast<std::uint32_t>(roll_info_count));
    auto const info_count = static_cast<std::size_t>(static_cast<std::uint32_t>(roll_info_count));
    auto const interval_count = static_cast<std::size_t>(static_cast<std::uint32_t>(roll_info_count - 1));
    std::vector<double> knots(info_count);
    std::vector<double> values(info_count);
    std::vector<engine::Spline::CubicPolynomial> polynomials(interval_count);
    auto accumulated_angle = 0.0;
    for (std::size_t index = 0; index < info_count; ++index) {
        auto const& info = roll_infos[index];
        auto const base = static_cast<std::int32_t>(std::floor(info.position));
        ASSERT(base >= 0 && base < static_cast<std::int32_t>(step_point_count));
        auto const fraction = info.position - static_cast<double>(base);
        auto const& point = step_points[static_cast<std::size_t>(static_cast<std::uint32_t>(base))];
        engine::Matrix4x3rm<double> frame;
        auto arc_length = 0.0;
        if (fraction > 0 && last_step_index > base) {
            auto const& next = step_points[static_cast<std::size_t>(base) + 1];
            engine::Quaternion<double> orientation;
            orientation.slerp_shortest(fraction, point.orientation, next.orientation);
            orientation.to_matrix(frame);
            auto const remaining = 1.0 - fraction;
            auto const position = point.position * remaining + next.position * fraction;
            frame.rows[0][3] = position.x;
            frame.rows[1][3] = position.y;
            frame.rows[2][3] = position.z;
            arc_length = point.cumulative_arc_length * remaining + fraction * next.cumulative_arc_length;
        } else {
            point.to_matrix(frame);
            arc_length = point.cumulative_arc_length;
        }
        auto const measured = info.vertical ? vertical_roll_angle(frame) : horizontal_roll_angle(frame);
        auto const correction = engine::radians_difference(engine::radians_difference(info.angle, measured), accumulated_angle);
        accumulated_angle = accumulated_angle + correction;
        values[index] = accumulated_angle;
        knots[index] = arc_length;
        if (index == 0) {
            continue;
        }
        auto const previous = knots[index - 1];
        auto knot = !(arc_length <= previous) ? arc_length : previous + KNOT_SPACING;
        if (static_cast<float>(knot) == static_cast<float>(previous)) {
            auto step = KNOT_SPACING;
            do {
                step = step + step;
                knot = knot + step;
            } while (static_cast<float>(knot) == static_cast<float>(previous));
        }
        knots[index] = knot;
    }
    if (!engine::Spline::build_interpolating_spline(interval_count, knots.data(), values.data(), 1, 1, polynomials.data(), 0, 0)) {
        log_message(engine::LogLevel::warning, "%s\n", "Knot spacing not strictly increasing!");
        log_message("%d knots\n", roll_info_count);
        std::size_t index = 0;
        do {
            log_message("%d: %f\n", static_cast<std::int32_t>(index), knots[index]);
            ++index;
        } while (index != info_count);
    }
    auto roll_at = [&](StepPoint const& point) {
        return engine::Spline::evaluate_interpolating_spline(interval_count, knots.data(), polynomials.data(), point.cumulative_arc_length);
    };
    apply_roll(step_points[0].orientation, roll_at(step_points[0]));
    auto previous_orientation = step_points[0].orientation;
    auto const roll_count = static_cast<std::size_t>(static_cast<std::uint32_t>(step_point_count));
    for (std::size_t index = 1; index < roll_count; ++index) {
        auto& point = step_points[index];
        apply_roll(point.orientation, roll_at(point));
        keep_hemisphere(point.orientation, previous_orientation);
    }
}

void BranchTrack::build_roll() {
    if (step_points.empty()) {
        return;
    }
    auto const count = step_points.size();
    engine::Vector3<double> const up = {.x = 0, .y = 1, .z = 0};
    engine::Matrix4x3rm<double> last_frame;
    step_points[count - 1].orientation.to_matrix(last_frame);
    auto const target_up = end_frame.rotate_vector(up);
    auto const current_up = last_frame.rotate_vector(up);
    auto const roll = engine::angle_between(target_up, current_up, true);
    if (count < 2) {
        return;
    }
    auto const last_index = static_cast<double>(count - 1);
    auto previous_orientation = step_points[0].orientation;
    for (std::size_t index = 1; index < count; ++index) {
        std::array<double, 4> const values = {0, 0, roll, roll};
        auto const angle = engine::Spline::interpolate_nonuniform_catmull_rom(true, true, values, static_cast<double>(index) / last_index, 0, 1, 0);
        auto& point = step_points[index];
        apply_roll(point.orientation, angle);
        keep_hemisphere(point.orientation, previous_orientation);
    }
}

void BranchTrack::build_traces(engine::Vector2<double> const& heartline_offset, engine::Vector2<double> const& third_trace_offset,
                                 engine::Vector2<double> const& fourth_trace_offset) {
    auto const count = step_points.size();
    auto const* first = step_points.empty() ? nullptr : step_points.data();
    engine::Vector2<double> const center = {.x = 0, .y = 0};
    traces[1].build(center, count, first, false);
    if (same_offset(heartline_offset, center)) {
        traces[0] = traces[1];
    } else {
        traces[0].build(heartline_offset, count, first, false);
    }
    if (same_offset(third_trace_offset, center)) {
        traces[2] = traces[1];
    } else if (same_offset(third_trace_offset, heartline_offset)) {
        traces[2] = traces[0];
    } else {
        traces[2].build(third_trace_offset, count, first, false);
    }
    if (same_offset(fourth_trace_offset, center)) {
        traces[3] = traces[1];
    } else if (same_offset(fourth_trace_offset, heartline_offset)) {
        traces[3] = traces[0];
    } else if (same_offset(fourth_trace_offset, third_trace_offset)) {
        traces[3] = traces[2];
    } else {
        traces[3].build(fourth_trace_offset, count, first, false);
    }
}

void CustomTrack::build_traces(bool build_second_trace, bool build_third_trace, bool build_fourth_trace,
                                 engine::Vector2<double> const& heartline_offset, engine::Vector2<double> const& third_trace_offset,
                                 engine::Vector2<double> const& fourth_trace_offset) {
    auto const count = step_points.size();
    auto const* first = step_points.empty() ? nullptr : step_points.data();
    std::array<engine::Vector2<double>, 4> const offsets = {{
        {.x = 0, .y = 0},
        {.x = -heartline_offset.x, .y = -heartline_offset.y},
        {.x = third_trace_offset.x - heartline_offset.x, .y = third_trace_offset.y - heartline_offset.y},
        {.x = fourth_trace_offset.x - heartline_offset.x, .y = fourth_trace_offset.y - heartline_offset.y},
    }};
    auto build = [&](std::size_t trace_index) {
        traces[trace_index].build(offsets[trace_index], count, first, closed_circuit);
    };
    build(0);
    if (build_second_trace) {
        if (same_offset(offsets[0], offsets[1])) {
            traces[1] = traces[0];
        } else {
            build(1);
        }
    }
    if (build_third_trace) {
        if (same_offset(offsets[2], offsets[0])) {
            traces[2] = traces[0];
        } else if (build_second_trace && same_offset(offsets[2], offsets[1])) {
            traces[2] = traces[1];
        } else {
            build(2);
        }
    }
    if (build_fourth_trace) {
        if (same_offset(offsets[3], offsets[0])) {
            traces[3] = traces[0];
        } else if (build_second_trace && same_offset(offsets[3], offsets[1])) {
            traces[3] = traces[1];
        } else if (build_third_trace && same_offset(offsets[3], offsets[2])) {
            traces[3] = traces[2];
        } else {
            build(3);
        }
    }
}

}
