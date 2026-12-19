#pragma once

#include "engine/vector.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/commands/park_command_with_index.hpp"

#include <cstdint>

namespace nolimits {
struct DepumpTarget {
    engine::Vector3<double> tolerance;
    double position_x;
    double position_y;
    double position_z;
    double weight;
    std::int32_t track_index;
    std::int32_t vertex_index;

    DepumpTarget(engine::Vector3<double> const& allowed, std::int32_t track, std::int32_t vertex)
        : tolerance(allowed), track_index(track), vertex_index(vertex) {
    }
};
}
