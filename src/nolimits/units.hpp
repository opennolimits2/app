#pragma once

#include "nolimits/config.hpp"

namespace nolimits::units {
constexpr double speed(double kmh) {
    return kmh / 3.6;
}

constexpr double kmh(double speed) {
    return speed * 3.6;
}

constexpr double acceleration(double g_force) {
    return g_force * config::gravity;
}

constexpr double g_force(double acceleration) {
    return acceleration / config::gravity;
}
}
