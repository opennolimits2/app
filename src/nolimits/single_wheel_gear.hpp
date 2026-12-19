#pragma once

#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
struct Gear;

struct SingleWheelGear : Gear {
    SingleWheelGear(std::int32_t index, double new_pivot_height, double new_coupling_distance);
    void update_object_frames() override;
};
}
