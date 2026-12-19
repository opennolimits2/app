#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct NLVertex;

struct TrackInterval {
    std::int32_t order = 0;
    std::int32_t step_count = 0;
    std::array<engine::Vector4<double>, 4> homogeneous_control_points;
    std::array<double, 64> normalized_arc_length;
    std::array<engine::Vector3<double>, 4> control_points;
    std::array<double, 4> weights;
    std::array<double, 6> knots;
    double parameter_start = 0;
    double parameter_end = 1;
    std::int32_t first_vertex_index = 0;
    std::int32_t vertex_count = 0;
    std::int32_t first_step_index = 0;

    void prepare(std::int32_t interval_order);
    void take_vertex(std::size_t point, NLVertex const& vertex);
    engine::Vector3<double> evaluate(double position) const;
    double invert_arc_length(double normalized_length) const;
};

}
