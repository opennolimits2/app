#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/depump_sample_position.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct DepumpRun {
    double length = 0;
    std::vector<DepumpSamplePosition> sample_positions;
    std::int32_t first_vertex_index;
    std::int32_t last_vertex_index;
    std::int32_t track_index;

    DepumpRun(std::int32_t first, std::int32_t last, std::int32_t track) : first_vertex_index(first), last_vertex_index(last), track_index(track) {
    }
};
}
