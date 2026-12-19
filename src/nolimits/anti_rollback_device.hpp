#pragma once

#include "nolimits/device.hpp"
#include "nolimits/rc_sound.hpp"

#include <cstdint>

namespace nolimits {
struct AntiRollbackDevice : Device {
    bool silent = false;
    bool active = false;

    AntiRollbackDevice(bool new_silent, bool new_active) : silent(new_silent), active(new_active) {}
};
}
