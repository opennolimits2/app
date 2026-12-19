#include "nolimits/motion_profile.hpp"

#include "engine/scalar_math.hpp"

#include <cfloat>

namespace nolimits {

namespace {


bool valid_profile(double duration, double ramp_time) {
    return !(duration < DBL_MIN) && !(ramp_time < 0.0);
}

double clamped_ramp_time(double duration, double ramp_time) {
    auto const half_duration = duration * 0.5;
    if (!(half_duration < ramp_time)) {
        return ramp_time;
    }
    if (half_duration <= duration) {
        return 0.0;
    }
    return half_duration;
}

}

double acceleration_limited_position(double duration, double distance, double ramp_time, double time) {
    if (!valid_profile(duration, ramp_time)) {
        return engine::signaling_not_a_number();
    }
    auto const ramp = clamped_ramp_time(duration, ramp_time);
    if (time <= 0.0) {
        return 0.0;
    }
    if (time >= duration) {
        return distance;
    }
    if (ramp == 0.0) {
        return time / duration * distance;
    }
    auto const acceleration = distance / (duration * ramp + ramp * -ramp);
    if (ramp >= time) {
        return acceleration * 0.5 * time * time;
    }
    if (duration - ramp >= time) {
        auto const cruise = (time - ramp) * (ramp * acceleration);
        return ramp * (acceleration * 0.5) * ramp + cruise;
    }
    auto const plateau = ramp * -2.0 + duration;
    auto const braking_time = time - ramp - plateau;
    auto const ramp_velocity = ramp * acceleration;
    auto const reached = ramp * (acceleration * 0.5) * ramp + plateau * ramp_velocity;
    auto const negative_half_acceleration = -(acceleration * 0.5);
    auto const braking = ramp_velocity * braking_time + braking_time * (braking_time * negative_half_acceleration);
    return reached + braking;
}

double jerk_limited_position(double duration, double distance, double ramp_time, double time) {
    if (!valid_profile(duration, ramp_time)) {
        return engine::signaling_not_a_number();
    }
    auto const ramp = clamped_ramp_time(duration, ramp_time);
    if (time <= 0.0) {
        return 0.0;
    }
    if (time >= duration) {
        return distance;
    }
    if (ramp == 0.0) {
        return time / duration * distance;
    }
    auto const cruise_end = duration - ramp;
    auto const velocity = distance / cruise_end;
    auto const peak_acceleration = (velocity + velocity) / ramp;
    auto const half_ramp = ramp * 0.5;
    if (half_ramp >= time) {
        return peak_acceleration * 0.16666666666666666 / half_ramp * time * time * time;
    }
    if (ramp >= time) {
        auto const rising = time - half_ramp;
        auto const jerk = peak_acceleration * 0.16666666666666666 / half_ramp;
        auto const ramp_cube = half_ramp * (half_ramp * half_ramp);
        auto const jerked = ramp_cube * jerk;
        auto const coasting = rising * velocity * 0.5;
        auto const falling = rising * (rising * (rising * (peak_acceleration * -0.3333333333333333 / ramp)));
        auto const accelerating = rising * (peak_acceleration * 0.5) * rising + falling;
        auto const ramped = coasting + jerked;
        return ramped + accelerating;
    }
    if (cruise_end >= time) {
        auto const ramped = half_ramp * velocity;
        auto const cruised = (time - ramp) * velocity;
        return ramped + cruised;
    }
    auto const braking_start = duration - half_ramp;
    auto const half_ramp_distance = half_ramp * velocity;
    auto const plateau = (ramp * -2.0 + duration) * velocity;
    auto const braking_jerk = peak_acceleration * -0.3333333333333333 / ramp;
    if (braking_start >= time) {
        auto const braking_time = time - cruise_end;
        auto const braking = braking_time * (braking_time * braking_jerk) * braking_time + velocity * braking_time;
        auto const reached = half_ramp_distance + plateau;
        return reached + braking;
    }
    auto const settling_time = time - braking_start;
    auto const braked = half_ramp * (half_ramp * braking_jerk) * half_ramp + half_ramp_distance;
    auto const settling_cubic = settling_time * (settling_time * (settling_time * (peak_acceleration * 0.3333333333333333 / ramp)));
    auto const settling_quadratic = settling_time * (peak_acceleration * -0.5) * settling_time + settling_cubic;
    auto const settling = velocity * 0.5 * settling_time + settling_quadratic;
    auto const reached = half_ramp_distance + plateau + braked;
    return reached + settling;
}

}
