#include "nolimits/spinning_car.hpp"

#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
Gear* SpinningCar::balancing_gear() const {
    return chassis->balancing_gear();
}

Car* SpinningCar::carrier() const {
    return chassis.get();
}

void SpinningCar::update_frame() {
    auto const& chassis_car = *chassis;
    auto const chassis_on_track = chassis_car.on_track;
    if (chassis_on_track) {
        set_sky_light_factor(chassis_car.sky_light_factor);
        engine::Matrix4x3rm<double> spun_frame;
        spin_model.apply(chassis_car.frame, spun_frame);
        if (spun_frame.differs_bitwise(frame)) {
            frame = spun_frame;
            mark_changed(RollThingChange::placement);
        }
    }
    set_on_track(chassis_on_track);
}

void SpinningCar::update(float time_step) {
    spin_model.update(frame, chassis->frame, time_step, spin_unlocked);
}

void SpinningCar::reset(void* context) {
    RollThing::reset(context);
    spin_model.reset();
    spin_model.center_of_mass = passenger_center_of_mass(false);
    spin_unlocked = false;
}

void SpinningCar::update_animations() {
    update_harness_animation();
    animate_wheels();
    update_rendered_objects();
    spin_model.reset();
    spin_unlocked = false;
}

void SpinningCar::randomize_passengers() {
    spin_model.center_of_mass = passenger_center_of_mass(true);
}

void SpinningCar::set_spin_unlocked(bool unlocked) {
    spin_unlocked = unlocked;
}

engine::Vector3<double> SpinningCar::passenger_center_of_mass(bool) const {
    return {};
}

SpinningCar::SpinningCar(std::shared_ptr<Car> const& chassis_pointer)
    : Car(static_cast<std::int16_t>(chassis_pointer->car_index)), chassis(chassis_pointer) {
    spin_model.reset();
}
}
