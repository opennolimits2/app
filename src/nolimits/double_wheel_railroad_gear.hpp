#pragma once

#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
struct Gear;

struct DoubleWheelRailroadGear : Gear {
    DoubleWheelRailroadGear(std::int32_t index, double new_half_bogie_spacing);
    void update_object_frames() override;
};
}
