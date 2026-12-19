#include "nolimits/single_wheel_gear.hpp"

#include "nolimits/gear.hpp"
#include "nolimits/roll_thing_objects.hpp"

#include <cstdint>

namespace nolimits {
SingleWheelGear::SingleWheelGear(std::int32_t index, double new_pivot_height, double new_coupling_distance)
    : Gear(index, 0.0, {.x = 0.0, .y = new_pivot_height, .z = new_coupling_distance}) {
}

void SingleWheelGear::update_object_frames() {
    apply_render_frame();
}
}
