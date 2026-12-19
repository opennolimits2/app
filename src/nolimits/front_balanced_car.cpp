#include "nolimits/front_balanced_car.hpp"

#include "engine/vector.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
Gear* FrontBalancedCar::balancing_gear() const {
    return front_gear.get();
}

void FrontBalancedCar::update_frame() {
    if (!begin_frame_update()) {
        return;
    }
    auto const& front = *front_gear;
    auto const& rear = *rear_gear;
    auto const coupled_at_pivot = rear.coupled_at_pivot || front.coupled_at_pivot;
    auto const direction = front.pivot_point - (coupled_at_pivot ? rear.pivot_point : rear.coupling_point);
    suspend_from_balancing_gear(front, direction);
}

FrontBalancedCar::FrontBalancedCar(std::int32_t index)
    : DoubleSuspendedCar(index) {
}
}
