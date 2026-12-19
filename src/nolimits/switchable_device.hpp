#pragma once

#include "nolimits/device.hpp"

namespace nolimits {
struct SwitchableDevice : Device {
    DeviceSlot slot = DeviceSlot::none;
    bool active = false;

    explicit SwitchableDevice(DeviceSlot new_slot) : slot(new_slot) {}

    virtual void set_active(bool new_active) = 0;
};
}
