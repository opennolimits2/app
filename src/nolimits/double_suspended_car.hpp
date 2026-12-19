#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct Gear;
struct Car;

struct DoubleSuspendedCar : Car {
    explicit DoubleSuspendedCar(std::int32_t index);

    std::shared_ptr<Gear> front_gear;
    std::shared_ptr<Gear> rear_gear;

    void suspend_from_balancing_gear(Gear const& gear, engine::Vector3<double> const& direction);
    bool begin_frame_update();
};
}
