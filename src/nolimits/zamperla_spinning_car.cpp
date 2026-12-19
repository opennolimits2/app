#include "nolimits/zamperla_spinning_car.hpp"

#include "engine/pseudo_number_generator.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/spinning_car.hpp"

#include <memory>

namespace nolimits {
engine::Vector3<double> ZamperlaSpinningCar::passenger_center_of_mass(bool randomized) const {
    if (!randomized) {
        return {.x = 0, .y = 0, .z = 0.18};
    }
    auto const lateral_fraction = engine::random_fraction();
    auto const lateral = (1.0 - lateral_fraction) * -0.08 + lateral_fraction * 0.08;
    auto const longitudinal_fraction = engine::random_fraction();
    auto const longitudinal = (1.0 - longitudinal_fraction) * 0.03 + longitudinal_fraction * 0.18;
    return {.x = lateral, .y = 0, .z = longitudinal};
}

ZamperlaSpinningCar::ZamperlaSpinningCar(std::shared_ptr<Car> const& chassis_pointer)
    : SpinningCar(chassis_pointer) {
    spin_model.mass = 300.0;
    spin_model.moment_of_inertia = 100.0;
    spin_model.maximum_speed = engine::radians(126.0);
    spin_model.return_speed = 0x1.c260f3fa8846ep-2;
    spin_model.friction = 0.0485;
    spin_model.pivot_offset = 0.0;
    spin_model.locks_forward_only = true;
}
}
