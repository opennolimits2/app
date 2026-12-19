#include "nolimits/device_backward_off_forward_control.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/device_control.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/special_track.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
void DeviceBackwardOffForwardControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const owner = coaster.get();
    auto enabled = false;
    char const* reason = nullptr;
    if (owner->paused) {
        reason = "Pause is activated";
    } else if (owner->emergency_stop) {
        reason = "Emergency Stop is activated";
    } else if (owner->running) {
        enabled = owner->block_mode == BlockMode::full_manual;
        reason = enabled ? nullptr : "Coaster needs to be in Full Manual Mode";
    } else {
        reason = "Coaster needs to be reset";
    }
    lamp_button.button.enable(enabled, reason);
    lamp_button.button.set_blinking(enabled);
    auto const direction = device->direction;
    lamp_button.set_lit(direction == DeviceDirection::forward || direction == DeviceDirection::backward);
    lamp_button.update(time);
    second_lamp.set_blinking(enabled);
    second_lamp.update(time);
    if (speed_view == nullptr) {
        return;
    }
    speed_view->set_enabled(enabled);
    if (speed_view == nullptr) {
        return;
    }
    auto const value = direction == DeviceDirection::backward ? -1 : (direction != DeviceDirection::forward ? 0 : 1);
    speed_view->set_integer_value(value);
}

void DeviceBackwardOffForwardControl::button_pressed(std::int32_t button) {
    if (button != 0 || has_speed_switch) {
        return;
    }
    device->set_direction(device->direction == DeviceDirection::off ? DeviceDirection::forward : DeviceDirection::off);
}

void DeviceBackwardOffForwardControl::value_changed(std::int32_t button, double value) {
    if (button != 1 || !has_speed_switch) {
        return;
    }
    auto const position = static_cast<std::int32_t>(value);
    if (position == -1) {
        device->set_direction(DeviceDirection::backward);
        return;
    }
    if (position == 1) {
        device->set_direction(DeviceDirection::forward);
        return;
    }
    device->set_direction(DeviceDirection::off);
}

DeviceBackwardOffForwardControl::DeviceBackwardOffForwardControl(std::string const& new_name, NLCoaster* new_coaster,
                                                                     BwdOffFwdSwitchableDevice* new_device, bool new_has_speed_switch)
    : DeviceControl(new_name, new_coaster), device(new_device), has_speed_switch(new_has_speed_switch) {}

DeviceBackwardOffForwardControl::~DeviceBackwardOffForwardControl() = default;
}
