#include "engine/spline_control_points.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::Tools {

namespace {

constexpr std::int32_t POINT_STRIDE = 0x18;

}

void build_chord_length_control_points(std::vector<Vector3<double>> const* points, Vector3<double> const* start_tangent,
                                       Vector3<double> const* end_tangent, std::vector<Vector3<double>>* control_points) {
    control_points->clear();
    auto const count = points->size();
    if (count < 3) {
        return;
    }
    std::unique_ptr<double[]> const knots(new double[count]);
    ASSERT((count >> 31) == 0);
    control_points->resize(count + 2);
    auto const* const data = points->data();
    knots[0] = 0.0;
    double accumulated = 0.0;
    for (std::size_t index = 1; index < count; ++index) {
        auto const delta_y = data[index].y - data[index - 1].y;
        auto const delta_x = data[index].x - data[index - 1].x;
        auto const delta_z = data[index].z - data[index - 1].z;
        auto const squared_y = delta_y * delta_y;
        auto const partial = delta_x * delta_x + squared_y;
        auto const total = delta_z * delta_z + partial;
        auto const distance = propagating_maximum(std::sqrt(total), 0x1p-22);
        accumulated = accumulated + distance;
        knots[index] = accumulated;
    }
    Spline::build_interpolating_spline_control_points(3, static_cast<std::int32_t>(count - 1), knots.get(), data, POINT_STRIDE, 0,
                                              &start_tangent->x, 0, &end_tangent->x, &control_points->data()->x);
}

}
