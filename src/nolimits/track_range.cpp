#include "nolimits/track_range.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"

#include <cstddef>

namespace nolimits {
void TrackRange::assign(StepCoord start, StepCoord end, Track on_track, bool over_end) {
    range_start = start;
    range_end = end;
    track = on_track;
    range_over_end = over_end;
}

void TrackRange::clear() {
    assign({}, {}, {}, false);
}

bool TrackRange::contains(StepCoord coord) const {
    if (range_over_end) {
        return coord.value >= range_start.value || coord.value <= range_end.value;
    }
    return coord.value >= range_start.value && coord.value <= range_end.value;
}

StepCoord TrackRange::wrapped_start() const {
    return range_start.wrapped_at_circuit_end(track);
}

StepCoord TrackRange::wrapped_end() const {
    return range_end.wrapped_at_circuit_end(track);
}

double TrackRange::length(TrackTrace trace_index) const {
    ASSERT(!track.empty());
    auto start = track.trace_distance(trace_index, range_start);
    auto end = track.trace_distance(trace_index, range_end);
    auto track_length = track.trace_length(trace_index);
    return track_distance_ahead(range_over_end, track.is_closed_circuit(), track_length, start, end);
}

double TrackRange::start_distance(TrackTrace trace_index) const {
    return track.trace_distance(trace_index, range_start);
}

double TrackRange::end_distance(TrackTrace trace_index) const {
    return track.trace_distance(trace_index, range_end);
}

double TrackRange::center_distance(TrackTrace trace_index) const {
    ASSERT(!track.empty());
    auto start = track.trace_distance(trace_index, range_start);
    auto end = track.trace_distance(trace_index, range_end);
    if (!range_over_end) {
        return (start + end) * 0.5;
    }
    auto track_length = track.trace_length(trace_index);
    auto center = (end + (track_length - start)) * 0.5 + start;
    auto wrap = center >= track_length ? track_length : 0.0;
    return center - wrap;
}

bool TrackRange::intersection(TrackRange const& other, TrackRange& result) const {
    ASSERT(!track.empty());
    if (track.base_track != other.track.base_track) {
        result.clear();
        return false;
    }
    auto closed_circuit = track.base_track->closed_circuit;
    if (other.range_over_end) {
        if (range_over_end) {
            ASSERT(closed_circuit);
            auto start = range_start.value > other.range_start.value ? range_start : other.range_start;
            auto end = other.range_end.value > range_end.value ? range_end : other.range_end;
            result.assign(start, end, track, true);
            return true;
        }
        ASSERT(closed_circuit);
        if (range_start.value < other.range_end.value) {
            auto end = other.range_end.value < range_end.value ? other.range_end : range_end;
            result.assign(range_start, end, track, false);
            return true;
        }
        if (!(range_end.value > other.range_start.value)) {
            result.clear();
            return false;
        }
        auto start = range_start.value < other.range_start.value ? other.range_start : range_start;
        result.assign(start, range_end, track, false);
        return true;
    }
    if (range_over_end) {
        ASSERT(closed_circuit);
        if (other.range_start.value < range_end.value) {
            auto end = other.range_end.value < range_end.value ? other.range_end : range_end;
            result.assign(other.range_start, end, track, false);
            return true;
        }
        if (!(other.range_end.value > range_start.value)) {
            result.clear();
            return false;
        }
        auto start = range_start.value < other.range_start.value ? other.range_start : range_start;
        result.assign(start, other.range_end, track, false);
        return true;
    }
    if (range_start.value >= other.range_start.value && range_end.value <= other.range_end.value) {
        result.assign(range_start, range_end, track, range_over_end);
        return true;
    }
    if (other.range_start.value >= range_start.value && other.range_end.value <= range_end.value) {
        result.assign(other.range_start, other.range_end, other.track, other.range_over_end);
        return true;
    }
    if (!(range_end.value > other.range_start.value) || !(range_start.value < other.range_end.value)) {
        result.clear();
        return false;
    }
    auto start = range_start.value < other.range_start.value ? other.range_start : range_start;
    auto end = other.range_end.value < range_end.value ? other.range_end : range_end;
    result.assign(start, end, track, false);
    return true;
}

bool TrackRange::merge(TrackRange const& other) {
    ASSERT(!track.empty());
    ASSERT(!other.track.empty());
    if (track.base_track != other.track.base_track) {
        return false;
    }
    auto upper = track.base_track->upper_step_coord().value;
    auto closed_circuit = track.base_track->closed_circuit;
    ASSERT(!range_over_end || closed_circuit);
    ASSERT(!other.range_over_end || closed_circuit);
    auto start = range_start.value;
    auto end = range_end.value;
    auto other_start = other.range_start.value;
    auto other_end = other.range_end.value;
    if ((end == start && range_over_end) || (start == 0 && end == upper) || (other_end == other_start && other.range_over_end) ||
        (other_start == 0 && other_end == upper && other.range_over_end)) {
        range_start = {};
        range_end = {.value = closed_circuit ? 0.0 : upper};
        range_over_end = closed_circuit;
        return true;
    }
    if (range_over_end && other.range_over_end) {
        ASSERT(start > end);
        ASSERT(other_start > other_end);
        auto merged_start = other_start < start ? other_start : start;
        range_start.value = merged_start;
        auto merged_end = end < other_end ? other_end : end;
        range_end.value = merged_end;
        if (!(merged_start <= merged_end)) {
            return true;
        }
        range_start = {};
        range_end = {};
        return true;
    }
    if (range_over_end) {
        ASSERT(start > end);
        if (other_start <= end) {
            if (other_end >= start) {
                range_start = {};
                range_end = {};
                range_over_end = true;
                return true;
            }
            range_end.value = other_end;
            range_over_end = true;
            return true;
        }
        if (other_end >= start) {
            range_start.value = other_start;
            return true;
        }
        return false;
    }
    if (other.range_over_end) {
        if (start <= other_end) {
            if (end >= other_start) {
                range_start = {};
                range_end = {};
                range_over_end = true;
                return true;
            }
            range_start.value = other_start;
            range_over_end = true;
            return true;
        }
        if (end >= other_start) {
            range_end.value = other_end;
            range_over_end = true;
            return true;
        }
        return false;
    }
    if (end == other_start) {
        range_end.value = other_end;
        if (start == 0 && other_end == upper && closed_circuit) {
            range_end = {};
            range_over_end = true;
        }
        return true;
    }
    if (start == other_end) {
        range_start.value = other_start;
        if (other_start == 0 && end == upper && closed_circuit) {
            range_end = {};
            range_over_end = true;
        }
        return true;
    }
    if (start == 0 && other_end == upper && closed_circuit) {
        if (end >= other_start) {
            range_start = {};
            range_end = {};
            range_over_end = true;
            return true;
        }
        range_start.value = other_start;
        range_over_end = true;
        return true;
    }
    if (other_start == 0 && end == upper && closed_circuit) {
        if (!(other_end >= start)) {
            range_end.value = other_end;
            range_over_end = true;
            return true;
        }
        range_start = {};
        range_end = {};
        range_over_end = true;
        return true;
    }
    if (start >= other_start && end <= other_end) {
        range_start.value = other_start;
        range_end.value = other_end;
        return true;
    }
    if (other_start >= start && other_end <= end) {
        return true;
    }
    if (!(end > other_start) || !(start < other_end)) {
        return false;
    }
    auto merged_start = other_start < start ? other_start : start;
    range_start.value = merged_start;
    auto merged_end = end < other_end ? other_end : end;
    range_end.value = merged_end;
    if (!closed_circuit || merged_start != 0) {
        return true;
    }
    if (upper == merged_end) {
        range_end = {};
        range_over_end = true;
    }
    return true;
}

void add_track_range(TrackRanges& ranges, TrackRange const& range) {
    if (range.range_end.value == range.range_start.value && !range.range_over_end) {
        return;
    }
    auto merged = range;
    auto index = ranges.size();
    while (index != 0) {
        if (!merged.merge(ranges[index - 1])) {
            index = index - 1;
            continue;
        }
        ranges.erase(ranges.begin() + static_cast<std::ptrdiff_t>(index - 1));
        index = ranges.size();
    }
    ranges.push_back(merged);
}

double track_ranges_length(TrackRanges const& ranges, TrackTrace trace_index) {
    if (ranges.empty()) {
        return 0;
    }
    auto total_length = ranges[0].length(trace_index);
    for (std::size_t index = 1; index < ranges.size(); ++index) {
        total_length += ranges[index].length(trace_index);
    }
    return total_length;
}

bool track_ranges_intersect(TrackRanges const& first, TrackRanges const& second) {
    if (first.empty() || second.empty()) {
        return false;
    }
    for (auto const& first_range : first) {
        for (auto const& second_range : second) {
            TrackRange intersection;
            if (first_range.intersection(second_range, intersection)) {
                return true;
            }
        }
    }
    return false;
}

bool TrackRange::first_intersection_in(TrackRanges const& ranges, TrackRange& intersection) const {
    for (auto const& candidate : ranges) {
        if (candidate.intersection(*this, intersection)) {
            return true;
        }
    }
    return false;
}

bool track_ranges_contain(TrackRanges const& ranges, NLTrackPos const& position) {
    for (auto index = ranges.size(); index > 0; --index) {
        auto const& range = ranges[index - 1];
        if (range.track.base_track == position.track.base_track && range.contains(position.step_coord)) {
            return true;
        }
    }
    return false;
}
}
