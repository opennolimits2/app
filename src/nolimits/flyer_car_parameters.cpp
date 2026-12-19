#include "nolimits/flyer_car_parameters.hpp"

#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"

#include <array>

namespace nolimits {
engine::Vector3<float> FlyerCarParameters::to_single_precision(std::array<double, 3> const& offsets) {
    return {.x = static_cast<float>(offsets[0]), .y = static_cast<float>(offsets[1]), .z = static_cast<float>(offsets[2])};
}
}
