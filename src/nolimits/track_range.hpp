#pragma once

#include "nolimits/step_coord.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_position.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct TrackRange {
    StepCoord range_start{};
    StepCoord range_end{};
    Track track{};
    bool range_over_end = false;

    bool contains(StepCoord coord) const;
    StepCoord wrapped_start() const;
    StepCoord wrapped_end() const;
    double length(TrackTrace trace_index) const;
    double start_distance(TrackTrace trace_index) const;
    double end_distance(TrackTrace trace_index) const;
    double center_distance(TrackTrace trace_index) const;
    bool intersection(TrackRange const& other, TrackRange& result) const;
    bool first_intersection_in(std::vector<TrackRange> const& ranges, TrackRange& intersection) const;
    bool merge(TrackRange const& other);
    void assign(StepCoord start, StepCoord end, Track on_track, bool over_end);
    void clear();
};

using TrackRanges = std::vector<TrackRange>;

void add_track_range(TrackRanges& ranges, TrackRange const& range);

double track_ranges_length(TrackRanges const& ranges, TrackTrace trace_index);

bool track_ranges_intersect(TrackRanges const& first, TrackRanges const& second);

bool track_ranges_contain(TrackRanges const& ranges, NLTrackPos const& position);

}
