#pragma once

#include "engine/vector.hpp"
#include "nolimits/spinning_car.hpp"

#include <memory>

namespace nolimits {
struct Car;

struct MackXtremeSpinnerSpinningCar : SpinningCar {
    explicit MackXtremeSpinnerSpinningCar(std::shared_ptr<Car> const& chassis_pointer);
    engine::Vector3<double> passenger_center_of_mass(bool randomized) const override;
};
}
