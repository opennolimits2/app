#include "nolimits/terrain_plane_fit.hpp"

#include "engine/linear_algebra.hpp"
#include "nolimits/terrain_fitted_plane.hpp"

namespace nolimits {
void TerrainPlaneFit::reset() {
    sums = {};
}

void TerrainPlaneFit::add_point(engine::Vector3<float> const& point) {
    sums[0] = point.x + sums[0];
    sums[1] = point.y + sums[1];
    sums[2] = point.z + sums[2];
    sums[3] += point.x * point.x;
    sums[4] += point.y * point.x;
    sums[5] += point.z * point.x;
    sums[6] += point.y * point.y;
    sums[7] += point.z * point.y;
    sums[8] += 1.0f;
}

void TerrainPlaneFit::solve() {
    engine::Matrix3x3<float> const matrix = {.columns = {{
                                               {.x = sums[3], .y = sums[4], .z = sums[0]},
                                               {.x = sums[4], .y = sums[6], .z = sums[1]},
                                               {.x = sums[0], .y = sums[1], .z = sums[8]},
                                           }}};
    engine::Vector3<float> const right_side = {.x = sums[5], .y = sums[7], .z = sums[2]};
    engine::Vector3<float> solution;
    engine::solve_matrix3x3(matrix, right_side, solution);
    plane.coefficient_x = -solution.x;
    plane.coefficient_y = -solution.y;
    plane.coefficient_z = 1.0f;
    auto const inverse_count = 1.0f / sums[8];
    auto const mean_x = sums[0] * inverse_count;
    auto const mean_y = inverse_count * sums[1];
    auto const mean_z = inverse_count * sums[2];
    auto residual = mean_y * plane.coefficient_y;
    residual = residual - mean_x * solution.x;
    plane.offset = -(mean_z + residual);
}
}
