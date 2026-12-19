#pragma once

namespace nolimits {

double acceleration_limited_position(double duration, double distance, double ramp_time, double time);

double jerk_limited_position(double duration, double distance, double ramp_time, double time);

}
