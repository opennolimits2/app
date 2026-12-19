#include "nolimits/settings.hpp"

namespace nolimits {
void FvdSettings::reset() {
    stall_speed = 0.8333333333333333;
    minimum_vertical_g_force = -1.0;
    maximum_vertical_g_force = 5.0;
    minimum_horizontal_g_force = -2.0;
    maximum_horizontal_g_force = 2.0;
    minimum_relative_roll = -100.0;
    maximum_relative_roll = 100.0;
    minimum_absolute_roll = -360.0;
    maximum_absolute_roll = 360.0;
    sampling_frequency = 200;
    transparency = 0.3f;
    vertical_spline_type = SplineInterpolationType::hermite;
    horizontal_spline_type = SplineInterpolationType::hermite;
    roll_spline_type = SplineInterpolationType::hermite;
    absolute_roll = false;
    constant_speed = false;
}
}
