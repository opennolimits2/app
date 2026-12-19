#include "nolimits/base_track.hpp"

#include "engine/allege.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/bogie_sample.hpp"
#include "nolimits/bogie_sample_totals.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
using Frame = engine::Matrix4x3rm<double>;

constexpr auto BODY_OFFSET = 0.376f;

constexpr auto LOWER_OFFSET = -0.376f;

constexpr auto INNER_OFFSET = 0.57f;

constexpr auto INNER_OFFSET_NEGATIVE = -0.57f;

constexpr auto CHORD_OFFSET = 0.568f;

constexpr auto CHORD_OFFSET_NEGATIVE = -0.568f;

constexpr auto CENTERING_SCALE = 0.33f;

constexpr engine::Vector3<double> BODY_PROBE = {0.0, -0.37599998712539673, 0.0};

double frame_heading(Frame const& frame) {
    auto const& rows = frame.rows;
    auto const pitch = std::atan2(-rows[1][2], std::sqrt(rows[0][2] * rows[0][2] + rows[2][2] * rows[2][2]));
    auto const steep = std::fabs(pitch) > 0x1.8da7e4p0;
    return std::atan2(steep ? rows[0][1] : -rows[0][2], steep ? -rows[2][1] : rows[2][2]);
}

Frame body_frame(Frame const& origin_frame, float heading, float tilt) {
    Frame body;
    auto const point = origin_frame.transform_point(BODY_PROBE);
    body.set_rotation_around_y(static_cast<double>(-heading));
    body.rotate_locally_around_z(static_cast<double>(tilt));
    body.rows[0][3] = point.x;
    body.rows[1][3] = point.y;
    body.rows[2][3] = point.z;
    body.translate_locally(0.0, BODY_OFFSET, 0.0);
    return body;
}

Frame without_translation_transposed(Frame const& frame) {
    auto result = frame;
    std::swap(result.rows[0][1], result.rows[1][0]);
    std::swap(result.rows[0][2], result.rows[2][0]);
    std::swap(result.rows[1][2], result.rows[2][1]);
    result.rows[0][3] = 0;
    result.rows[1][3] = 0;
    result.rows[2][3] = 0;
    return result;
}
}

double BaseTrack::side_angle(StepCoord coord, double lateral_offset, Frame const& frame_at_coord) const {
    auto const distance = trace_distance(TrackTrace::center, coord);
    auto const behind = step_coord_from_distance(TrackTrace::center, distance + -0.3, nullptr, nullptr);
    auto const ahead = step_coord_from_distance(TrackTrace::center, distance + 0.3, nullptr, nullptr);
    Frame behind_frame;
    Frame ahead_frame;
    matrix_at(TrackTrace::center, behind, true, behind_frame);
    matrix_at(TrackTrace::center, ahead, true, ahead_frame);
    auto const transposed = without_translation_transposed(frame_at_coord);
    engine::Vector3<double> const probe = {lateral_offset, 0.0, 0.0};
    auto const ahead_point = ahead_frame.transform_point(probe);
    auto const behind_point = behind_frame.transform_point(probe);
    auto const difference = transposed.rotate_vector({ahead_point.x - behind_point.x, ahead_point.y - behind_point.y, ahead_point.z - behind_point.z});
    return std::atan2(difference.y, -difference.z);
}

void BaseTrack::rail_segment_frames(double const* step_coord, Frame* frame, Frame* first, Frame* second, Frame* third, Frame* fourth,
                                      Frame* fifth) {
    auto const* const coaster = this->coaster();
    auto const style_id = coaster->style->style_id;
    StepCoord const origin_coord = {*step_coord};
    if (style_id != CoasterStyleId::rmc && style_id != CoasterStyleId::rmc_launch) {
        matrix_at(TrackTrace::center, origin_coord, true, *frame);
        *first = *frame;
        *second = *frame;
        *third = *frame;
        *fourth = *frame;
        *fifth = *frame;
        return;
    }
    Frame origin_frame;
    matrix_at(TrackTrace::center, origin_coord, true, origin_frame);
    *frame = origin_frame;
    auto const origin_distance = trace_distance(TrackTrace::center, origin_coord);
    auto const& origin_rows = origin_frame.rows;
    auto heading = static_cast<float>(frame_heading(origin_frame));
    auto tilt = static_cast<float>(std::atan2(origin_rows[1][0], origin_rows[1][1]));
    auto body = body_frame(origin_frame, heading, tilt);
    auto const left_chord = chord_heading(origin_coord, CHORD_OFFSET_NEGATIVE);
    auto const right_chord = chord_heading(origin_coord, CHORD_OFFSET);
    auto left_probe = origin_frame;
    left_probe.rotate_locally_around_x(left_chord);
    left_probe.translate_locally(INNER_OFFSET_NEGATIVE, LOWER_OFFSET, 0.0);
    auto right_probe = origin_frame;
    right_probe.rotate_locally_around_x(right_chord);
    right_probe.rows[0][3] = right_probe.rows[0][3] + INNER_OFFSET;
    right_probe.rows[1][3] = right_probe.rows[1][3] + LOWER_OFFSET;
    right_probe.rows[2][3] = right_probe.rows[2][3] + 0.0;
    auto left_body = body;
    left_body.translate_locally(INNER_OFFSET_NEGATIVE, LOWER_OFFSET, 0.0);
    auto right_body = body;
    right_body.translate_locally(INNER_OFFSET, LOWER_OFFSET, 0.0);
    double left_accumulated = 0;
    double right_accumulated = 0;
    double lateral = 0;
    for (std::int32_t round = 0; round < 3; ++round) {
        for (std::int32_t pass = 0; pass < 3; ++pass) {
            auto left_inverse = left_probe;
            left_inverse.invert_rigid();
            auto const left_local = left_inverse.transform_point(to_translation(left_body));
            left_probe.translate_locally(0.0, 0.0, left_local.z);
            left_accumulated += left_local.z;
            auto right_inverse = right_probe;
            right_inverse.invert_rigid();
            auto const right_local = right_inverse.transform_point(to_translation(right_body));
            right_probe.translate_locally(0.0, 0.0, right_local.z);
            auto const delta_x = left_probe.rows[0][3] - right_probe.rows[0][3];
            auto const delta_y = left_probe.rows[1][3] - right_probe.rows[1][3];
            auto const delta_z = left_probe.rows[2][3] - right_probe.rows[2][3];
            auto const squared_y = delta_y * delta_y;
            auto const length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + squared_y));
            right_accumulated += right_local.z;
            auto const half = std::fmax(length + -1.14f, 0.0) * 0.5;
            lateral = half + INNER_OFFSET;
            left_body = body;
            left_body.translate_locally(-lateral, LOWER_OFFSET, 0.0);
            right_body = body;
            right_body.translate_locally(lateral, LOWER_OFFSET, 0.0);
            auto const left_coord = step_coord_from_distance(TrackTrace::center, origin_distance - left_accumulated, nullptr, nullptr);
            auto const right_coord = step_coord_from_distance(TrackTrace::center, origin_distance - right_accumulated, nullptr, nullptr);
            matrix_at(TrackTrace::center, left_coord, true, left_probe);
            matrix_at(TrackTrace::center, right_coord, true, right_probe);
            Frame left_frame;
            matrix_at(TrackTrace::center, left_coord, true, left_frame);
            auto const left_angle = side_angle(left_coord, CHORD_OFFSET_NEGATIVE, left_frame);
            Frame right_frame;
            matrix_at(TrackTrace::center, right_coord, true, right_frame);
            auto const right_angle = side_angle(right_coord, CHORD_OFFSET, right_frame);
            left_probe.rotate_locally_around_x(left_angle);
            left_probe.translate_locally(INNER_OFFSET_NEGATIVE, LOWER_OFFSET, 0.0);
            right_probe.rotate_locally_around_x(right_angle);
            right_probe.translate_locally(INNER_OFFSET, LOWER_OFFSET, 0.0);
        }
        auto const probe_x = right_probe.rows[0][3] - left_probe.rows[0][3];
        auto const probe_y = right_probe.rows[1][3] - left_probe.rows[1][3];
        auto const probe_z = right_probe.rows[2][3] - left_probe.rows[2][3];
        auto const probe_squared_y = probe_y * probe_y;
        auto const probe_length = std::sqrt(probe_z * probe_z + (probe_x * probe_x + probe_squared_y));
        engine::Vector3<double> direction = {};
        if (!(probe_length < engine::negligible_magnitude<double>)) {
            auto const inverse = 1.0 / probe_length;
            direction = {probe_x * inverse, probe_y * inverse, probe_z * inverse};
        }
        auto const next_heading = frame_heading(origin_frame);
        auto const squared_x = direction.x * direction.x;
        auto const squared_z = direction.z * direction.z;
        auto const horizontal = std::sqrt(squared_x + squared_z);
        auto next_tilt = std::atan2(direction.y, horizontal);
        if (origin_rows[1][1] < 0.0) {
            next_tilt = std::atan2(direction.y, -horizontal);
        }
        heading = static_cast<float>(next_heading);
        tilt = static_cast<float>(next_tilt);
        body = body_frame(origin_frame, heading, tilt);
        left_body = body;
        left_body.translate_locally(-lateral, LOWER_OFFSET, 0.0);
        right_body = body;
        right_body.translate_locally(lateral, LOWER_OFFSET, 0.0);
        auto left_inverse = left_probe;
        left_inverse.invert_rigid();
        auto const left_point = left_inverse.transform_point(to_translation(left_body));
        auto right_inverse = right_probe;
        right_inverse.invert_rigid();
        auto const right_point = right_inverse.transform_point(to_translation(right_body));
        auto const sum_x = right_point.x + left_point.x;
        auto const sum_y = left_point.y + right_point.y;
        auto const sum_z = left_point.z + right_point.z;
        auto const shift_x = (sum_x * -0.5) * CENTERING_SCALE;
        auto const shift_y = (sum_y * -0.5) * CENTERING_SCALE;
        auto const shift_z = (sum_z * -0.5) * CENTERING_SCALE;
        right_body.translate_locally(shift_x, shift_y, shift_z);
        left_body.translate_locally(shift_x, shift_y, shift_z);
        body.translate_locally(shift_x, shift_y, shift_z);
    }
    auto left_inverse = left_probe;
    left_inverse.invert_rigid();
    auto const left_point = left_inverse.transform_point(to_translation(left_body));
    auto right_inverse = right_probe;
    right_inverse.invert_rigid();
    auto const right_point = right_inverse.transform_point(to_translation(right_body));
    auto const sum_x = right_point.x + left_point.x;
    auto const sum_y = left_point.y + right_point.y;
    auto const sum_z = left_point.z + right_point.z;
    auto const shift_x = sum_x * -0.5;
    auto const shift_y = sum_y * -0.5;
    auto const shift_z = sum_z * -0.5;
    right_body.translate_locally(shift_x, shift_y, shift_z);
    left_body.translate_locally(shift_x, shift_y, shift_z);
    body.translate_locally(shift_x, shift_y, shift_z);
    *first = body;
    *second = left_probe;
    second->translate_locally(INNER_OFFSET, BODY_OFFSET, 0.0);
    *third = left_body;
    *fourth = right_probe;
    fourth->translate_locally(INNER_OFFSET_NEGATIVE, BODY_OFFSET, 0.0);
    *fifth = right_body;
}

void BaseTrack::load_branch_frame(StepCoord coord, engine::Matrix4x3rm<float>& frame) const {
    engine::Matrix4x3rm<double> branch_frame;
    matrix_at(TrackTrace::center, coord, false, branch_frame);
    engine::convert(branch_frame, frame);
}

double BaseTrack::trace_distance(TrackTrace trace_index, StepCoord coord) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    return trace(trace_index).distance_at(coord);
}

double BaseTrack::trace_length(TrackTrace trace_index) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    return trace(trace_index).total_length;
}

StepCoord BaseTrack::step_coord_from_distance(TrackTrace trace_index, double distance, std::int32_t* step_index,
                                                  double* step_fraction) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    return trace(trace_index).step_coord_from_distance(distance, step_index, step_fraction);
}

double BaseTrack::shortest_trace_distance(TrackTrace trace_index, double from, double to) const {
    return shortest_track_distance(closed_circuit, trace_length(trace_index), from, to);
}

double BaseTrack::total_arc_length() const {
    if (step_points.empty()) {
        return 0;
    }
    return step_points.back().cumulative_arc_length;
}

StepCoord BaseTrack::step_coord_from_arc_length(double arc_length) const {
    auto const count = static_cast<std::int32_t>(step_points.size());
    if (count < 2) {
        return {};
    }
    auto point = [&](std::int32_t point_index) -> StepPoint const& {
        return step_points[static_cast<std::size_t>(point_index)];
    };
    auto const last_index = count - 1;
    auto clamped_arc_length = 0.0;
    if (arc_length > 0) {
        clamped_arc_length = std::min(point(last_index).cumulative_arc_length, arc_length);
    }
    auto lower = 0;
    auto upper = count;
    do {
        auto middle = lower + (upper - lower) / 2;
        if (clamped_arc_length < point(middle).cumulative_arc_length) {
            upper = middle;
        } else {
            lower = middle;
        }
    } while (upper - lower > 1);
    ASSERT(lower >= 0 && lower < count);
    auto fraction = 0.0;
    auto interpolated = false;
    if (lower < last_index) {
        auto const start = point(lower).cumulative_arc_length;
        auto const span = point(lower + 1).cumulative_arc_length - start;
        if (span > engine::Spline::small_magnitude_bound) {
            auto const position = (clamped_arc_length - start) / span;
            if (position > 0) {
                fraction = std::fmin(position, 1.0);
            }
            interpolated = true;
        }
    }
    if (!interpolated && lower == last_index) {
        fraction = 1;
        --lower;
    }
    ASSERT(lower >= 0 && lower < last_index);
    return {.value = fraction + static_cast<double>(lower)};
}

void BaseTrack::end_extents(TrackEndExtents* extents) const {
    *extents = {};
}

void BaseTrack::compute_cumulative_arc_length() {
    if (step_points.empty()) {
        return;
    }
    auto previous = step_points.front().position;
    step_points.front().cumulative_arc_length = 0;
    auto arc_length = 0.0;
    for (auto point = step_points.begin() + 1; point != step_points.end(); ++point) {
        auto const& position = point->position;
        auto const delta_x = position.x - previous.x;
        auto const delta_y = position.y - previous.y;
        auto const delta_z = position.z - previous.z;
        arc_length = arc_length + std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
        point->cumulative_arc_length = arc_length;
        previous = position;
    }
}

BaseTrack::BaseTrack() = default;

BaseTrack::~BaseTrack() {
    for (auto const& point : track_points) {
        point->base_track = nullptr;
    }
    track_points.clear();
}

BranchTrack const* BaseTrack::as_branch_track() const {
    return nullptr;
}

void BaseTrack::placed_frame(engine::Matrix4x3rm<float>& frame) const {
    frame = engine::Matrix4x3rm<float>::identity();
}

namespace {
constexpr std::int32_t SEARCH_WINDOW = 10;

double squared_distance(engine::Vector3<double> const& from, engine::Vector3<double> const& to) {
    auto const delta_x = from.x - to.x;
    auto const delta_y = from.y - to.y;
    auto const delta_z = from.z - to.z;
    return delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y);
}
}

bool BaseTrack::nearest_step_coord(TrackTrace trace_index, bool from_distance, engine::Vector3<double> const* point, double* step_coord,
                                     double distance) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    auto const size = step_points.size();
    ASSERT(size < std::size_t(INT32_MAX));
    auto const count = static_cast<std::int32_t>(size);
    if (count == 0) {
        return false;
    }
    auto const& trace = this->trace(trace_index);
    if (from_distance) {
        std::int32_t step_index;
        *step_coord = trace.step_coord_from_distance(distance, &step_index, nullptr).value;
        auto const last_index = count - 1;
        auto const clamped = step_index > 0 ? std::min(step_index, last_index) : 0;
        auto best_index = clamped;
        auto best_distance = squared_distance(step_points[clamped].position_at_offset(trace.planar_offset), *point);
        auto const window_start = clamped > SEARCH_WINDOW ? std::min(clamped - SEARCH_WINDOW, last_index) : 0;
        auto const window_end = clamped > -SEARCH_WINDOW ? std::min(clamped + SEARCH_WINDOW, last_index) : 0;
        if (window_start <= window_end) {
            for (auto index = window_start; index != window_end + 1; ++index) {
                auto const candidate = squared_distance(step_points[index].position_at_offset(trace.planar_offset), *point);
                if (candidate < best_distance) {
                    best_index = index;
                    best_distance = candidate;
                }
            }
        }
        *step_coord = static_cast<double>(best_index);
        return true;
    }
    if (count >= 2) {
        std::int32_t best_index = -1;
        std::int32_t second_index = -1;
        auto best_distance = static_cast<double>(FLT_MAX);
        auto second_distance = static_cast<double>(FLT_MAX);
        for (std::int32_t index = 0; index != count; ++index) {
            auto const candidate = squared_distance(step_points[index].position_at_offset(trace.planar_offset), *point);
            auto const previous_best_index = best_index;
            if (candidate < best_distance) {
                best_index = index;
                second_index = previous_best_index;
                second_distance = best_distance;
                best_distance = candidate;
            } else if (candidate < second_distance) {
                second_index = index;
                second_distance = candidate;
            }
        }
        auto const gap = best_index - second_index;
        if ((gap < 0 ? -gap : gap) != 1) {
            *step_coord = static_cast<double>(best_index);
            return count > 1;
        }
        auto const first = step_points[best_index].position_at_offset(trace.planar_offset);
        auto const second = step_points[second_index].position_at_offset(trace.planar_offset);
        engine::Vector3<float> const start = {.x = static_cast<float>(first.x), .y = static_cast<float>(first.y), .z = static_cast<float>(first.z)};
        engine::Vector3<float> const direction = {.x = static_cast<float>(second.x - first.x),
                                                .y = static_cast<float>(second.y - first.y),
                                                .z = static_cast<float>(second.z - first.z)};
        auto const direction_length_squared = direction.z * direction.z + (direction.x * direction.x + direction.y * direction.y);
        if (direction_length_squared >= FLT_MIN) {
            engine::Vector3<float> const target = {
                .x = static_cast<float>(point->x), .y = static_cast<float>(point->y), .z = static_cast<float>(point->z)};
            float parameter;
            engine::squared_distance_to_segment(target, start, direction, parameter);
            auto const signed_parameter = best_index > second_index ? -parameter : parameter;
            *step_coord = static_cast<double>(signed_parameter + static_cast<float>(best_index));
        } else {
            *step_coord = static_cast<double>(best_index);
        }
    }
    return count > 1;
}

CustomTrack const* BaseTrack::as_custom_track() const {
    return nullptr;
}

namespace {
constexpr std::int32_t MAXIMUM_TRACK_POINT_COUNT = 0x7ffffffe;

constexpr std::uint32_t TRACK_POINT_ADDED_CHANGES = 8;
}

void BaseTrack::single_precision_frame_at(TrackTrace trace_index, bool world_space, engine::Matrix4x3rm<float>* frame,
                                            StepCoord coord) const {
    engine::Matrix4x3rm<double> double_frame;
    matrix_at(trace_index, coord, world_space, double_frame);
    engine::convert(double_frame, *frame);
}

void BaseTrack::add_track_point(TrackPoint* point) {
    auto const count = track_points.size();
    if (count >= INT32_MAX) {
        engine::throw_runtime_exception("Too many objects");
    }
    insert_track_point(static_cast<std::int32_t>(count), point);
}

void BaseTrack::insert_track_point(std::int32_t index, TrackPoint* point) {
    ASSERT(index >= 0 && index <= static_cast<std::int32_t>(track_points.size()));
    ASSERT(static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(MAXIMUM_TRACK_POINT_COUNT));
    point->base_track = this;
    track_points.insert(track_points.begin() + static_cast<std::uint32_t>(index), engine::IntrusivePointer<TrackPoint>::retained(point));
    auto* const owner = const_cast<NLCoaster*>(this->coaster());
    if (owner == nullptr) {
        return;
    }
    std::uint32_t const changes = TRACK_POINT_ADDED_CHANGES;
    owner->add_changes(changes);
}

void BaseTrack::remove_track_point(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, track_points.size());
    auto const target = track_points.begin() + static_cast<std::ptrdiff_t>(position);
    (*target)->base_track = nullptr;
    track_points.erase(target);
    auto* const owner = const_cast<NLCoaster*>(this->coaster());
    if (owner == nullptr) {
        return;
    }
    std::uint32_t const changes = TRACK_POINT_ADDED_CHANGES;
    owner->add_changes(changes);
}

TrackPoint* BaseTrack::track_point(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, track_points.size());
    return track_points[position].get();
}

std::int32_t BaseTrack::track_point_index(TrackPoint const* point) const {
    auto const count = static_cast<std::int32_t>(track_points.size());
    if (count < 1) {
        return -1;
    }
    auto const limit = static_cast<std::size_t>(static_cast<std::uint32_t>(count));
    for (std::size_t index = 0; index != limit; ++index) {
        ASSERT(index != track_points.size());
        if (track_points[index].get() == point) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::int32_t BaseTrack::track_trigger_point_count() const {
    std::int32_t found = 0;
    for (auto const& track_point : track_points) {
        if (track_point->as_track_trigger_point() != nullptr) {
            ++found;
        }
    }
    return found;
}

namespace {
constexpr auto EPSILON = 0x1p-22;
}

double BaseTrack::speed_at(StepCoord coord) const {
    auto const count = step_points.size();
    auto* const owner = const_cast<NLCoaster*>(coaster());
    if (count == 0 || owner == nullptr) {
        return 0.0;
    }
    owner->compute_track_speeds();
    auto const floored = coord.floor();
    auto const fraction = coord.fraction();
    auto const* const steps = step_points.data();
    if (floored < 0) {
        return steps->speed;
    }
    if (count - 1 <= static_cast<std::size_t>(static_cast<std::uint32_t>(floored))) {
        return steps[count - 1].speed;
    }
    auto const* const current = steps + static_cast<std::uint32_t>(floored);
    return current->speed * (1.0 - fraction) + fraction * current[1].speed;
}

double BaseTrack::ride_time_at(StepCoord coord) const {
    auto const count = step_points.size();
    auto* const owner = const_cast<NLCoaster*>(coaster());
    if (count == 0 || owner == nullptr) {
        return 0.0;
    }
    owner->compute_refined_track_speeds();
    auto const floored = coord.floor();
    auto const fraction = coord.fraction();
    auto const* const steps = step_points.data();
    if (floored < 0) {
        return steps->ride_time;
    }
    if (count - 1 <= static_cast<std::size_t>(static_cast<std::uint32_t>(floored))) {
        return steps[count - 1].ride_time;
    }
    auto const* const current = steps + static_cast<std::uint32_t>(floored);
    auto const current_time = current->ride_time;
    auto const next_time = current[1].ride_time;
    if (current_time < 0.0 || next_time < 0.0) {
        return fraction < 0.5 ? current_time : next_time;
    }
    if (current_time > next_time) {
        return fraction < 0.5 ? current_time : next_time;
    }
    return current_time * (1.0 - fraction) + fraction * next_time;
}

bool BaseTrack::propagate_step_point_speeds(double entry_speed, bool already_started) {
    auto* const owner = const_cast<NLCoaster*>(coaster());
    auto const& offset = trace(TrackTrace::backbone).planar_offset;
    std::vector<BogieSample> buffer;
    BogieSampleTotals totals;
    auto const step_count = step_points.size();
    ASSERT(step_count < std::size_t(INT32_MAX));
    if (static_cast<std::uint32_t>(step_count) == 0) {
        return false;
    }
    auto const& trains = owner->trains;
    if (static_cast<std::int32_t>(trains.size()) >= 1) {
        ASSERT(!trains.empty());
        auto* const train = trains[0].get();
        auto const bogie_count = static_cast<std::int64_t>(train->bogie_count);
        buffer.resize(static_cast<std::size_t>(bogie_count));
        auto const sample_total = static_cast<std::uint32_t>(bogie_count);
        if (static_cast<std::int32_t>(sample_total) >= 1) {
            for (std::uint32_t index = 0; index != sample_total; ++index) {
                auto* const gear = train->bogie(static_cast<std::int32_t>(index));
                auto* const sample = &buffer[index];
                sample->set_train_distances(gear->train_point_offset, gear->train_offset, train->occupancy_length);
            }
        }
    }
    auto const first_step_speed = step_points.data()->speed + EPSILON;
    auto const changed = first_step_speed < entry_speed;
    auto const not_already_started = !already_started;
    if (!changed && !not_already_started) {
        return false;
    }
    step_points.data()->speed = entry_speed;
    NLTrackPos start_position;
    NLTrackPos sample_position;
    start_position.step_coord = {};
    start_position.track.base_track = this;
    if (!buffer.empty()) {
        for (std::size_t index = 0; index != buffer.size(); ++index) {
            sample_position = start_position;
            auto* const sample = &buffer[index];
            owner->move_position(sample->train_point_offset, sample_position, TrackTrace::backbone, false, nullptr);
            sample->begin(sample_position, owner, &offset);
        }
    }
    auto const sample_count = static_cast<double>(buffer.size());
    auto const sample_weight = !buffer.empty() ? 1.0 / sample_count : 0.0;
    auto speed = entry_speed;
    auto const half_speed = speed * 0.5;
    auto const kinetic_scale = half_speed * speed;
    auto const kinetic_positive = kinetic_scale * sample_count;
    auto const kinetic_negative = -(kinetic_scale * sample_count);
    auto energy = speed < 0 ? kinetic_negative : kinetic_positive;
    start_position = {};
    if (static_cast<std::int32_t>(step_count) < 2) {
        return changed;
    }
    auto const step_total = static_cast<std::uint32_t>(step_count);
    for (std::size_t step_index = 1; step_index != step_total; ++step_index) {
        auto* const steps = step_points.data();
        start_position.step_coord = {.value = static_cast<double>(static_cast<std::int32_t>(step_index))};
        start_position.track.base_track = this;
        totals = BogieSampleTotals();
        if (!buffer.empty()) {
            for (std::size_t index = 0; index != buffer.size(); ++index) {
                sample_position = start_position;
                auto* const sample = &buffer[index];
                owner->move_position(sample->train_point_offset, sample_position, TrackTrace::backbone, false, nullptr);
                sample->advance(sample_position, totals, speed);
            }
        }
        auto const height_energy_choice = !totals.ignores_height_energy ? totals.height_energy : -0.0;
        energy = energy + height_energy_choice;
        if (totals.friction_energy >= energy) {
            if (energy > 0) {
                energy = 0.0;
            }
        } else {
            energy = energy - totals.friction_energy;
        }
        if (totals.has_peak) {
            auto peak_energy = totals.peak_value * totals.peak_value;
            peak_energy = peak_energy * 0.5;
            peak_energy = peak_energy * sample_count;
            energy = energy < peak_energy ? peak_energy : energy;
        }
        totals.normalize();
        auto const mean_length = totals.length_sum;
        if (totals.first_group_normalized) {
            auto limit = totals.first_group_sum * totals.first_group_sum;
            limit = limit * 0.5;
            limit = limit * sample_count;
            double delta;
            if (limit > energy) {
                delta = totals.first_group_curve.x * mean_length;
                delta = delta * sample_count;
                if (energy + delta > limit) {
                    delta = limit - energy;
                }
            } else {
                delta = 0;
                if (limit < energy) {
                    delta = mean_length * -totals.first_group_curve.y;
                    delta = delta * sample_count;
                    if (energy + delta < limit) {
                        delta = limit - energy;
                    }
                }
            }
            energy = energy + delta;
        }
        if (totals.second_group_normalized) {
            auto limit = totals.second_group_sum * totals.second_group_sum;
            limit = limit * 0.5;
            limit = limit * sample_count;
            double delta;
            if (limit > energy) {
                delta = totals.second_group_curve.x * mean_length;
                delta = delta * sample_count;
                if (energy + delta > limit) {
                    delta = limit - energy;
                }
            } else {
                delta = 0;
                if (limit < energy) {
                    delta = mean_length * -totals.second_group_curve.y;
                    delta = delta * sample_count;
                    if (energy + delta < limit) {
                        delta = limit - energy;
                    }
                }
            }
            energy = energy + delta;
        }
        auto const doubled_energy = energy + energy;
        auto const speed_squared = sample_weight * doubled_energy;
        speed = energy > 0 ? std::sqrt(speed_squared) : 0.0;
        auto* const step = steps + step_index;
        auto const raised = !(speed <= step->speed);
        if (!(not_already_started || raised)) {
            return false;
        }
        energy = std::fmax(energy, 0.0);
        step->speed = speed;
    }
    return changed;
}

bool BaseTrack::propagate_step_point_speeds_from_rest() {
    return propagate_step_point_speeds(0.0, false);
}

bool BaseTrack::propagate_continued_step_point_speeds() {
    StepPoint const* end;
    if (closed_circuit && step_points.size() > 1) {
        end = step_points.data() + step_points.size();
    } else {
        auto* const previous = previous_base_track();
        if (previous == nullptr) {
            return false;
        }
        if (previous->step_points.begin() == previous->step_points.end()) {
            return false;
        }
        end = previous->step_points.data() + previous->step_points.size();
    }
    auto const speed = end[-1].speed;
    if (!(speed >= EPSILON)) {
        return false;
    }
    return propagate_step_point_speeds(speed, true);
}

namespace {
constexpr double UNVISITED_RIDE_TIME = -1.0;

constexpr double LIFT_EXTRA_TIME = 3.0;
}

bool BaseTrack::owner_blocks_refinement() {
    auto* const owner = coaster();
    if (owner == nullptr) {
        return false;
    }
    return owner->operating_mode == OperatingMode::maintenance_guarded || owner->operating_mode == OperatingMode::scripted;
}

void BaseTrack::reset_step_point_ride_times() {
    for (auto* step_point = step_points.data(); step_point != step_points.data() + step_points.size(); ++step_point) {
        step_point->ride_time = UNVISITED_RIDE_TIME;
    }
    visited_stop_sections.clear();
    if (owner_blocks_refinement()) {
        return;
    }
    TrackSegmentation const sections_copy = segmentation;
    if (sections_copy.sections.begin() != sections_copy.sections.end() && !step_points.empty()) {
        auto const count = step_points.size();
        for (auto* section : sections_copy.sections) {
            if (section->settings.type != SectionType::station) {
                continue;
            }
            bool found = false;
            std::size_t slowest = 0;
            double slowest_speed = 0;
            for (std::size_t index = 0; index != count; ++index) {
                auto const coord = StepCoord{.value = static_cast<double>(static_cast<std::int32_t>(index))};
                if (!section->range.contains(coord)) {
                    continue;
                }
                auto const speed = step_points[index].speed;
                if (!found || speed < slowest_speed) {
                    found = true;
                    slowest = index;
                    slowest_speed = speed;
                }
            }
            if (found) {
                step_points[slowest].ride_time = 0;
            }
        }
    }
    auto const trigger_count = track_trigger_point_count();
    for (std::int32_t trigger_index = 0; trigger_index != trigger_count; ++trigger_index) {
        auto* const trigger_point = track_trigger_point(trigger_index);
        if (trigger_point->trigger_type != TriggerType::reset_time_comb) {
            continue;
        }
        auto const coord = step_coord_from_vertex_span_position(trigger_point->vertex_span_position);
        auto const index = static_cast<std::int64_t>(coord.rounded());
        if (step_points.size() <= static_cast<std::uint64_t>(index)) {
            continue;
        }
        step_points[static_cast<std::size_t>(index)].ride_time = 0;
    }
}

bool BaseTrack::propagate_step_point_ride_times() {
    if (owner_blocks_refinement()) {
        return false;
    }
    if (step_points.empty()) {
        return false;
    }
    auto const count = step_points.size();
    bool changed = false;
    if (count >= 2) {
        for (std::size_t index = 0; index != count - 1; ++index) {
            auto* const steps = step_points.data();
            auto& current = steps[index];
            auto const current_time = current.ride_time;
            if (!(current_time >= 0.0)) {
                continue;
            }
            auto& following = steps[index + 1];
            if (!(following.ride_time == UNVISITED_RIDE_TIME)) {
                continue;
            }
            auto const current_speed = current.speed;
            if (!(current_speed >= 0.0)) {
                continue;
            }
            auto const following_speed = following.speed;
            if (!(following_speed >= 0.0)) {
                continue;
            }
            engine::Matrix4x3rm<double> matrix;
            current.to_matrix(matrix);
            auto const from = matrix.transform_point_xy(trace(TrackTrace::backbone).planar_offset);
            following.to_matrix(matrix);
            auto const to = matrix.transform_point_xy(trace(TrackTrace::backbone).planar_offset);
            auto const delta_x = from.x - to.x;
            auto const delta_y = from.y - to.y;
            auto const delta_z = from.z - to.z;
            auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
            auto const half_speed_sum = (current_speed + following_speed) * 0.5;
            auto const duration = length / half_speed_sum;
            if (half_speed_sum >= EPSILON && !(current_speed < EPSILON)) {
                following.ride_time = current_time + duration;
                changed = true;
                continue;
            }
            auto const section_count = static_cast<std::int32_t>(segmentation.sections.size());
            if (section_count < 1) {
                continue;
            }
            auto const limited_duration = engine::propagating_minimum(duration, 10.0);
            auto const next_coord = StepCoord{.value = static_cast<double>(static_cast<std::int32_t>(index + 1))};
            NLSection* section = nullptr;
            bool contained = false;
            for (std::uint32_t offset = 0; offset != static_cast<std::uint32_t>(section_count); ++offset) {
                section = segmentation.sections.data()[offset];
                if (section->range.contains(next_coord)) {
                    contained = true;
                    break;
                }
            }
            if (!contained || section == nullptr) {
                continue;
            }
            auto const type = section->settings.type;
            double value;
            if (type == SectionType::station) {
                value = 0.0;
            } else if (type == SectionType::lift) {
                if (!section->settings.lift_stop_and_go) {
                    continue;
                }
                if (visited_stop_sections.contains(section)) {
                    auto const sum = current_time + limited_duration;
                    value = sum + 0.0;
                } else if (visited_stop_sections.insert(section).second) {
                    auto const sum = current_time + 0.0;
                    value = sum + LIFT_EXTRA_TIME;
                } else {
                    auto const sum = current_time + 0.0;
                    value = sum + LIFT_EXTRA_TIME;
                }
            } else if (type == SectionType::brake) {
                if (!section->settings.complete_stop) {
                    continue;
                }
                auto const wait_time = section->settings.wait_time;
                if (visited_stop_sections.contains(section)) {
                    auto const sum = current_time + limited_duration;
                    value = 0.0 + sum;
                } else {
                    visited_stop_sections.insert(section);
                    auto const sum = current_time + 0.0;
                    value = wait_time + sum;
                }
            } else {
                continue;
            }
            following.ride_time = value;
            changed = true;
        }
    }
    auto* const steps = step_points.data();
    auto const last_time = steps[count - 1].ride_time;
    if (!(last_time >= 0.0)) {
        return changed;
    }
    StepPoint* target = steps;
    if (!closed_circuit) {
        auto* const next = next_base_track();
        if (next == nullptr) {
            return changed;
        }
        if (next->step_points.begin() == next->step_points.end()) {
            return changed;
        }
        target = next->step_points.data();
    }
    if (!(target->ride_time < 0.0)) {
        return changed;
    }
    target->ride_time = last_time;
    return true;
}

namespace {
constexpr auto CHORD_HALF_LENGTH = 0.3;
}

double BaseTrack::chord_heading(StepCoord const& coord, double lateral_offset) const {
    engine::Matrix4x3rm<double> frame;
    matrix_at(TrackTrace::center, coord, true, frame);
    auto const distance = trace_distance(TrackTrace::center, coord);
    auto const behind = step_coord_from_distance(TrackTrace::center, distance + -CHORD_HALF_LENGTH, nullptr, nullptr);
    auto const ahead = step_coord_from_distance(TrackTrace::center, distance + CHORD_HALF_LENGTH, nullptr, nullptr);
    engine::Matrix4x3rm<double> behind_frame;
    matrix_at(TrackTrace::center, behind, true, behind_frame);
    engine::Matrix4x3rm<double> ahead_frame;
    matrix_at(TrackTrace::center, ahead, true, ahead_frame);
    auto inverse = frame;
    inverse.transpose_rotation();
    inverse.rows[0][3] = 0;
    inverse.rows[1][3] = 0;
    inverse.rows[2][3] = 0;
    engine::Vector3<double> const lateral = {.x = lateral_offset, .y = 0, .z = 0};
    auto const ahead_point = ahead_frame.transform_point(lateral);
    auto const behind_point = behind_frame.transform_point(lateral);
    auto const local = inverse.rotate_vector(ahead_point - behind_point);
    return std::atan2(local.y, -local.z);
}
}
