#include "nolimits/gerstlauer_spinning_car.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/car.hpp"
#include "nolimits/spinning_car.hpp"

#include <memory>

namespace nolimits {
GerstlauerSpinningCar::GerstlauerSpinningCar(std::shared_ptr<Car> const& chassis_pointer)
    : SpinningCar(chassis_pointer) {
    spin_model.mass = 300.0;
    spin_model.moment_of_inertia = 100.0;
    spin_model.maximum_speed = engine::radians(126.0);
    spin_model.return_speed = 0x1.c260f3fa8846ep-2;
    spin_model.friction = 0.097;
    spin_model.pivot_offset = -0.5;
}
}
