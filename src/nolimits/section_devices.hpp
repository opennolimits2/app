#pragma once

namespace nolimits {
struct SectionDevices {
    bool friction_tires = false;
    bool linear_motors = false;
    bool friction_brakes = false;
    bool magnetic_brakes = false;

    bool has_any() const {
        return friction_tires || linear_motors || friction_brakes || magnetic_brakes;
    }

    bool has_friction_device() const {
        return friction_brakes || friction_tires;
    }
};
}
