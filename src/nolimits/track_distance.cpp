#include "nolimits/track_distance.hpp"

#include "engine/allege.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nolimits {

double advance_track_position(bool closed_circuit, bool allow_beyond_ends, double track_length, double position, double distance) {
    auto advanced = position + distance;
    if (advanced < 0) {
        if (!closed_circuit) {
            return allow_beyond_ends ? advanced : 0;
        }
        if (!(track_length > 0)) {
            return 0;
        }
        auto wrapped = advanced;
        do {
            wrapped = wrapped + track_length;
        } while (wrapped < 0);
        return wrapped;
    }
    if (!(advanced >= track_length)) {
        return advanced;
    }
    if (!closed_circuit) {
        return allow_beyond_ends ? advanced : track_length;
    }
    if (!(track_length > 0)) {
        return 0;
    }
    auto wrapped = advanced;
    do {
        wrapped = wrapped - track_length;
    } while (wrapped >= track_length);
    return wrapped;
}

double shortest_track_distance(bool closed_circuit, double track_length, double from, double to) {
    auto direct = std::fabs(to - from);
    if (!closed_circuit) {
        return direct;
    }
    auto remaining_after_from = track_length - from;
    auto remaining_after_to = track_length - to;
    auto wrapped = remaining_after_from < remaining_after_to ? remaining_after_from + to : remaining_after_to + from;
    return wrapped < direct ? wrapped : direct;
}

double track_distance_ahead(bool wrap_around, bool closed_circuit, double track_length, double from, double to) {
    auto ahead = to - from;
    if (ahead > 0) {
        return ahead;
    }
    if (wrap_around && closed_circuit) {
        return ahead + track_length;
    }
    return 0;
}

std::int32_t segment_count(SegmentRounding rounding, double length, double spacing) {
    if (length <= 0) {
        return 0;
    }
    auto const ratio = length / spacing;
    if (rounding == SegmentRounding::up) {
        return std::max(static_cast<std::int32_t>(std::ceil(ratio)), 1);
    }
    if (rounding == SegmentRounding::down) {
        return std::max(static_cast<std::int32_t>(std::floor(ratio)), 1);
    }
    auto const half = ratio >= 0 ? 0.5 : -0x1.ffffffffffffcp-2;
    return std::max(static_cast<std::int32_t>(ratio + half), 1);
}

double segment_boundary_position(std::int32_t index, std::int32_t count, double track_length, double range_length, double from, double to) {
    if (index == 0) {
        return from;
    }
    if (index == count) {
        return to;
    }
    ASSERT(index >= 0 && index <= count);
    auto position = index * range_length / count + from;
    if (from >= to && position >= track_length) {
        auto wrapped = position - track_length;
        if (wrapped >= to) {
            return to;
        }
        return wrapped;
    }
    return position;
}

}
