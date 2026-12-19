#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/spin_model.hpp"

#include <array>
#include <memory>

namespace nolimits {
struct Gear;
struct Car;

struct SpinningCar : Car {
    explicit SpinningCar(std::shared_ptr<Car> const& chassis_pointer);
    void update(float time_step) override;
    void update_frame() override;
    Gear* balancing_gear() const override;
    Car* carrier() const override;
    void reset(void* context) override;
    void update_animations() override;
    void randomize_passengers() override;
    void set_spin_unlocked(bool unlocked) override;
    virtual engine::Vector3<double> passenger_center_of_mass(bool randomized) const;

    std::shared_ptr<Car> chassis;
    SpinModel spin_model;
    bool spin_unlocked = false;
};
}
