#include "nolimits/section.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_station.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void SectionOrSegment::clear() {
    coaster = nullptr;
    range.track.base_track = nullptr;
}

SectionRange SectionOrSegment::section_range() const {
    return {
        .trace_length = track()->trace_length(TrackTrace::station_spline),
        .length = length(TrackTrace::station_spline),
        .start = start_distance(TrackTrace::station_spline),
        .end = end_distance(TrackTrace::station_spline),
    };
}

double SectionOrSegment::station_distance(SectionRange const& range, std::int32_t segment, std::int32_t segment_count, double offset) const {
    auto const distance = segment_boundary_position(segment, segment_count, range.trace_length, range.length, range.start, range.end);
    if (offset == 0) {
        return distance;
    }
    auto const trace_length = track()->trace_length(TrackTrace::station_spline);
    auto const closed = track()->is_closed_circuit();
    return advance_track_position(closed, false, trace_length, distance, offset);
}

void SectionOrSegment::station_track_frame(bool leveled, double distance, engine::Matrix4x3rm<float>& frame) const {
    track()->single_precision_frame_at_distance(TrackTrace::station_spline, distance, false, frame);
    auto const forward_x = frame.rows[0][2];
    auto const forward_y = frame.rows[1][2];
    auto const forward_z = frame.rows[2][2];
    auto const pitch = std::fabs(std::atan2(-forward_y, std::sqrt(forward_x * forward_x + forward_z * forward_z)));
    if (leveled && std::fabs(forward_y) < 0.9f) {
        auto const bank = std::atan2(frame.rows[1][0], frame.rows[1][1]);
        auto const heading = std::atan2(forward_x, forward_z);
        auto const translation_x = frame.rows[0][3];
        auto const translation_y = frame.rows[1][3];
        auto const translation_z = frame.rows[2][3];
        frame.set_rotation_around_y(heading);
        frame.rotate_locally_around_z(bank);
        frame.rows[0][3] = translation_x;
        frame.rows[1][3] = translation_y;
        frame.rows[2][3] = translation_z;
    }
    if (pitch < engine::radians(45.0f)) {
        remove_frame_roll(frame);
    }
}

Track const* SectionOrSegment::track() const {
    ASSERT(!range.track.empty());
    return &range.track;
}

double SectionOrSegment::advance_from_start(TrackTrace trace_index, bool from_given_start, double distance, double given_start) const {
    ASSERT(!range.track.empty());
    auto start = given_start;
    if (!from_given_start) {
        start = range.track.trace_distance(trace_index, range.range_start);
    }
    auto const length = range.track.trace_length(trace_index);
    return advance_track_position(range.track.is_closed_circuit(), false, length, start, distance);
}

double SectionOrSegment::distance_from_start(TrackTrace trace_index, double distance) const {
    ASSERT(!range.track.empty());
    auto const track_length = range.track.trace_length(trace_index);
    ASSERT(!range.track.empty());
    auto const closed_circuit = range.track.is_closed_circuit();
    auto const half_length = range.length(trace_index) * 0.5;
    ASSERT(!range.track.empty());
    auto const start = range.track.trace_distance(trace_index, range.range_start);
    auto const second_length = range.track.trace_length(trace_index);
    auto const second_closed_circuit = range.track.is_closed_circuit();
    auto const center = advance_track_position(second_closed_circuit, false, second_length, start, half_length);
    auto const direct = distance - center;
    if (!closed_circuit) {
        return half_length + direct;
    }
    if (distance > center) {
        auto const backwards = track_length - distance + center;
        return half_length + (backwards < direct ? -backwards : direct);
    }
    if (distance < center) {
        auto const forwards = track_length - center + distance;
        return half_length + (forwards < -direct ? forwards : direct);
    }
    return half_length + direct;
}

double SectionOrSegment::start_distance(TrackTrace trace_index) const {
    return range.start_distance(trace_index);
}

double SectionOrSegment::end_distance(TrackTrace trace_index) const {
    return range.end_distance(trace_index);
}

double SectionOrSegment::length(TrackTrace trace_index) const {
    return range.length(trace_index);
}

void SectionOrSegment::sample_positions(std::size_t count, engine::Vector3<float>* positions) const {
    auto const length = range.length(TrackTrace::center);
    ASSERT(!range.track.empty());
    double step;
    if (count >= 4) {
        step = length / static_cast<double>(count - 1);
    } else {
        if (count == 0) {
            return;
        }
        step = length * 0.5;
        if (count == 1) {
            positions[0] = range.track.position_on_trace(range.range_start, step);
            return;
        }
    }
    positions[0] = range.track.position_on_trace(range.range_start, 0.0);
    for (std::size_t index = 0; index != count - 1; ++index) {
        ASSERT(!range.track.empty());
        auto const offset = index == count - 2 ? length : step * static_cast<double>(index + 1);
        positions[index + 1] = range.track.position_on_trace(range.range_start, offset);
    }
}

SectionOrSegment::~SectionOrSegment() = default;
}
