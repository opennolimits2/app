#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/bts_spike_vertical_coaster_style.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/spinning_car.hpp"

#include <array>
#include <memory>

namespace nolimits {
struct Car;

struct BTSSpikeVerticalSpinningCar : SpinningCar {
    BTSSpikeVerticalSpinningCar(std::shared_ptr<Car> const& chassis_pointer, BTSSpikeVerticalCoasterStyle const* style);
    engine::Vector3<double> passenger_center_of_mass(bool randomized) const override;

    double center_of_mass_offset = 0;

private:
    static double centered_random();
};
}
