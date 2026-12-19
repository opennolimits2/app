#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/spinning_car.hpp"

#include <array>
#include <memory>

namespace nolimits {
struct Car;

struct GerstlauerSpinningCar : SpinningCar {
    explicit GerstlauerSpinningCar(std::shared_ptr<Car> const& chassis_pointer);
    engine::Vector3<double> passenger_center_of_mass(bool randomized) const override;
};
}
