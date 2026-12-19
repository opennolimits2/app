#pragma once

#include "engine/matrix.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_trace.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct StepPoint;

struct Trace {
    double total_length = 0;
    engine::Vector2<double> planar_offset;
    std::vector<double> cumulative_length;
    bool offset_is_zero = true;

    double distance_at(StepCoord coord) const;
    StepCoord step_coord_from_distance(double distance, std::int32_t* step_index, double* step_fraction) const;
    bool matrix_at(std::vector<StepPoint> const& step_points, bool closed_circuit, engine::Matrix4x3rm<double>& matrix, StepCoord coord) const;
    void build(engine::Vector2<double> const& offset, std::size_t count, StepPoint const* step_points, bool closed_circuit);
};

}
