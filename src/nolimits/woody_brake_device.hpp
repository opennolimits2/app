#pragma once

#include "nolimits/brake_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/friction_brake_device.hpp"
#include "nolimits/rc_sound.hpp"

#include <memory>

namespace nolimits {
struct WoodyBrakeDevice : FrictionBrakeDevice {
    using FrictionBrakeDevice::FrictionBrakeDevice;

    std::shared_ptr<RCSound> create_friction_sound(engine::JobState* job) override;
    std::shared_ptr<RCSound> create_closing_sound(engine::JobState* job) override;
    std::shared_ptr<RCSound> create_opening_sound(engine::JobState* job) override;
};
}
