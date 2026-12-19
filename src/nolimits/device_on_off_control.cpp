#include "nolimits/device_on_off_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/device_control.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switchable_device.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
void DeviceOnOffControl::update(std::uint32_t time, PlayEventList**) {
    auto const* reason = coaster->full_manual_blocker();
    auto const allowed = reason == nullptr;
    lamp_button.button.enable(allowed, reason);
    lamp_button.button.set_blinking(allowed);
    lamp_button.set_lit(device->active);
    lamp_button.update(time);
}

void DeviceOnOffControl::button_pressed(std::int32_t pressed) {
    if (pressed != 0) {
        return;
    }
    device->set_active(!device->active);
    lamp_button.button.flash_pressed();
}

DeviceOnOffControl::DeviceOnOffControl(std::string const& new_name, NLCoaster* new_coaster, SwitchableDevice* new_device)
    : DeviceControl(new_name, new_coaster), device(new_device) {}

DeviceOnOffControl::~DeviceOnOffControl() = default;
}
