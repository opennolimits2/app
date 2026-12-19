#pragma once

#include "engine/vector.hpp"

#include <vector>

namespace engine::Tools {

void build_chord_length_control_points(std::vector<Vector3<double>> const* points, Vector3<double> const* start_tangent,
                                       Vector3<double> const* end_tangent, std::vector<Vector3<double>>* control_points);

}
