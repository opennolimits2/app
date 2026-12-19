#include "nolimits/double_wheel_railroad_gear.hpp"

#include "nolimits/gear.hpp"
#include "nolimits/roll_thing_objects.hpp"

#include <cstdint>

namespace nolimits {
DoubleWheelRailroadGear::DoubleWheelRailroadGear(std::int32_t index, double new_half_bogie_spacing)
    : Gear(index, new_half_bogie_spacing, {}) {
}

void DoubleWheelRailroadGear::update_object_frames() {
    apply_render_frame();
}
}
