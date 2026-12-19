#pragma once

#include "nolimits/device.hpp"

namespace nolimits {
struct BwdOffFwdSwitchableDevice : Device {
    DeviceSlot slot = DeviceSlot::none;
    DeviceDirection direction = DeviceDirection::off;

    explicit BwdOffFwdSwitchableDevice(DeviceSlot new_slot) : slot(new_slot) {}

    virtual void set_direction(DeviceDirection new_direction) = 0;
    virtual void configure(double speed, double acceleration, double deceleration) = 0;
    virtual double speed() const = 0;
    virtual void set_creep(bool creep) = 0;
    virtual bool supports_creep() const = 0;
};
}
