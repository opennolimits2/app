#include "nolimits/mack_xtreme_spinner_spinning_car.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/car.hpp"
#include "nolimits/spinning_car.hpp"

#include <memory>

namespace nolimits {
MackXtremeSpinnerSpinningCar::MackXtremeSpinnerSpinningCar(std::shared_ptr<Car> const& chassis_pointer)
    : SpinningCar(chassis_pointer) {
    spin_model.mass = 300.0;
    spin_model.moment_of_inertia = 100.0;
    spin_model.maximum_speed = engine::radians(126.0);
    spin_model.return_speed = 0x1.c260f3fa8846ep-2;
    spin_model.lock_acceleration = 0.6;
    spin_model.lock_deceleration = 1.2;
    spin_model.friction = 0.097f;
    spin_model.pivot_offset = -0.96;
    spin_model.locks_in_spin_direction = true;
}
}
