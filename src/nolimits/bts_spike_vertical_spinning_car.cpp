#include "nolimits/bts_spike_vertical_spinning_car.hpp"

#include "engine/pseudo_number_generator.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/bts_spike_vertical_coaster_style.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/spinning_car.hpp"
#include "nolimits/units.hpp"

#include <memory>

namespace nolimits {
double BTSSpikeVerticalSpinningCar::centered_random() {
    return (engine::random_fraction() * 2.0 + -1.0) + -0.5;
}

engine::Vector3<double> BTSSpikeVerticalSpinningCar::passenger_center_of_mass(bool randomized) const {
    auto const offset = -center_of_mass_offset;
    if (!randomized) {
        return {.x = offset, .y = 0, .z = 0};
    }
    auto const lateral = centered_random() * static_cast<double>(0.08f) + offset;
    auto const longitudinal = centered_random() * static_cast<double>(0.8f) * static_cast<double>(0.16f);
    return {.x = lateral, .y = 0, .z = longitudinal};
}

BTSSpikeVerticalSpinningCar::BTSSpikeVerticalSpinningCar(std::shared_ptr<Car> const& chassis_pointer, BTSSpikeVerticalCoasterStyle const* style)
    : SpinningCar(chassis_pointer) {
    auto const& spin_engine = style->spin_engine;
    spin_model.mass = spin_engine.mass;
    spin_model.moment_of_inertia = spin_engine.moment_of_inertia;
    spin_model.maximum_speed = spin_engine.max_rotation_speed;
    spin_model.return_speed = 0x1.c260f3fa8846ep-2;
    spin_model.friction = units::acceleration(spin_engine.rolling_resistance);
    spin_model.pivot_offset = 0;
    spin_model.locks_forward_only = true;
    center_of_mass_offset = spin_engine.center_of_mass_shift_x;
}
}
