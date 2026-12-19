#include "nolimits/base_two_state_switch_ride_control.hpp"

#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
void BaseTwoStateSwitchRideControl::value_changed(std::int32_t button, double value) {
    if (button != 0) {
        return;
    }
    set_control_value(value != 0.0);
}

BaseTwoStateSwitchRideControl::~BaseTwoStateSwitchRideControl() = default;
}
