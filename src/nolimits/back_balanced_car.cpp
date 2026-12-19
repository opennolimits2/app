#include "nolimits/back_balanced_car.hpp"

#include "engine/vector.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
Gear* BackBalancedCar::balancing_gear() const {
    return rear_gear.get();
}

void BackBalancedCar::update_frame() {
    if (!begin_frame_update()) {
        return;
    }
    auto const& front = *front_gear;
    auto const& rear = *rear_gear;
    auto const coupled_at_pivot = rear.coupled_at_pivot || front.coupled_at_pivot;
    auto const direction = (coupled_at_pivot ? front.pivot_point : front.coupling_point) - rear.pivot_point;
    suspend_from_balancing_gear(rear, direction);
}

BackBalancedCar::BackBalancedCar(std::int32_t index)
    : DoubleSuspendedCar(index) {
}
}
