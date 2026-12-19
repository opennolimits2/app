#pragma once

#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
struct Gear;

struct FrontBalancedCar : DoubleSuspendedCar {
    explicit FrontBalancedCar(std::int32_t index);
    void update_frame() override;
    Gear* balancing_gear() const override;
};
}
