#include "nolimits/ride_control_lamp_button.hpp"

#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
void RideControlLampButton::set_lit(bool new_lit) {
    if (lit == new_lit) {
        return;
    }
    lit = new_lit;
    if (lamp_view == nullptr) {
        return;
    }
    lamp_view->set_boolean_value(blink_lit || new_lit);
}
}
