#include "nolimits/terrain_fitted_plane.hpp"

#include "engine/game_object.hpp"

#include <cmath>

namespace nolimits {
void TerrainFittedPlane::begin_range(float& upper_offset, float& lower_offset, float& error) const {
    upper_offset = offset;
    lower_offset = offset;
    error = 0;
}

void TerrainFittedPlane::extend_range(engine::Vector3<float> const& point, float& upper_offset, float& lower_offset, float& error) const {
    auto lower_residual = -coefficient_x * point.x - lower_offset;
    lower_residual = lower_residual - coefficient_y * point.y;
    auto upper_residual = -coefficient_x * point.x - upper_offset;
    upper_residual = upper_residual - coefficient_y * point.y;
    auto const slope_term = coefficient_y * point.y;
    auto plane_value = coefficient_x * point.x + slope_term;
    plane_value = plane_value + point.z;
    auto const lower_distance = std::fabs(point.z - lower_residual);
    auto const upper_distance = std::fabs(point.z - upper_residual);
    auto const current_error = error;
    auto const lower_error = lower_distance > current_error ? lower_distance : current_error;
    if (lower_distance > current_error || upper_distance > lower_error) {
        error = upper_distance > lower_error ? upper_distance : lower_error;
    }
    plane_value = -plane_value;
    if (point.z > lower_residual) {
        lower_offset = plane_value;
    }
    if (point.z < upper_residual) {
        upper_offset = plane_value;
    }
}
}
