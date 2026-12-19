#pragma once

#include <cstdint>

namespace nolimits {

enum class SegmentRounding {
    nearest,
    up,
    down,
};

double advance_track_position(bool closed_circuit, bool allow_beyond_ends, double track_length, double position, double distance);

double shortest_track_distance(bool closed_circuit, double track_length, double from, double to);

double track_distance_ahead(bool wrap_around, bool closed_circuit, double track_length, double from, double to);

std::int32_t segment_count(SegmentRounding rounding, double length, double spacing);

double segment_boundary_position(std::int32_t index, std::int32_t count, double track_length, double range_length, double from, double to);

}
