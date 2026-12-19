#include "nolimits/main_application.hpp"

namespace nolimits {
void ControllerVibration::reset() {
    active = false;
    on_active_section = false;
    speed = 0.0f;
    vertical_force = 1.0f;
    lateral_force = 0.0f;
    longitudinal_force = 0.0f;
    track_acceleration = 0.0f;
}
}
