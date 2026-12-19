#include "nolimits/spin_model.hpp"

#include "engine/angle.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace nolimits {
namespace {
constexpr std::uint8_t WARM_UP_STEP_COUNT = 11;
constexpr std::uint8_t MAXIMUM_RETURN_PASS = 4;
constexpr double PI = std::numbers::pi;

double slowed_by_friction(double velocity, double friction_step) {
    if (velocity > 0) {
        if (friction_step > velocity) {
            return 0;
        }
        return velocity - friction_step;
    }
    if (velocity < 0) {
        if (friction_step > -velocity) {
            return 0;
        }
        return velocity + friction_step;
    }
    return velocity;
}
}

SpinModel::SpinModel() {
    force_accumulator.state = GForceAccumulatorState::waiting_for_frame;
    force_accumulator.averaging = false;
    force_accumulator.force = {};
    mass = 300.0;
    moment_of_inertia = 100.0;
    maximum_speed = engine::radians(126.0);
    return_speed = 0x1.c260f3fa8846ep-2;
    lock_acceleration = 2.0;
    lock_deceleration = 4.0;
    friction = 0.097f;
    pivot_offset = -0.55f;
    center_of_mass = {};
    locks_forward_only = false;
    locks_in_spin_direction = false;
}

void SpinModel::reset() {
    angle = 0;
    force_accumulator.reset();
    warm_up_steps = 0;
    center_of_mass = {};
    angular_velocity = 0;
    previous_chassis_frame = engine::Matrix4x3rm<double>::identity();
    lock_state = SpinLockState::locked;
    return_pass = 0;
}

void SpinModel::update(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double> const& chassis_frame, float time_step, bool unlocked) {
    if (!(time_step >= 0x1p-22f)) {
        return;
    }
    if (warm_up_steps < WARM_UP_STEP_COUNT) {
        ++warm_up_steps;
        previous_chassis_frame = chassis_frame;
        return;
    }
    auto force = engine::Vector4<double>{};
    force_accumulator.accumulate(frame, 0, time_step, force);
    auto const chassis_forward = chassis_frame.rotate_vector({.x = 0, .y = 0, .z = -1});
    auto const& previous_rows = previous_chassis_frame.rows;
    auto const previous_inverse_rotation = engine::Matrix4x3rm<double>{.rows = {{
        {previous_rows[0][0], previous_rows[1][0], previous_rows[2][0], 0},
        {previous_rows[0][1], previous_rows[1][1], previous_rows[2][1], 0},
        {previous_rows[0][2], previous_rows[1][2], previous_rows[2][2], 0},
    }}};
    auto const relative_forward = previous_inverse_rotation.rotate_vector(chassis_forward);
    auto const yaw = std::atan2(relative_forward.x, 1.0);
    auto const step = static_cast<double>(time_step);
    if (unlocked) {
        spin_freely(force, yaw / step, step);
    } else {
        switch (lock_state) {
        case SpinLockState::locked:
            break;
        case SpinLockState::free:
            lock_state = SpinLockState::braking;
            return_pass = 1;
            [[fallthrough]];
        case SpinLockState::braking:
            if (locks_in_spin_direction) {
                brake_in_spin_direction(step);
            } else {
                brake(step);
            }
            break;
        case SpinLockState::returning_forward:
            return_to_rest(step, true);
            break;
        case SpinLockState::returning_backward:
            return_to_rest(step, false);
            break;
        case SpinLockState::settling:
            settle(step);
            break;
        }
    }
    previous_chassis_frame = chassis_frame;
}

void SpinModel::spin_freely(engine::Vector4<double> const& force, double yaw_rate, double step) {
    lock_state = SpinLockState::free;
    auto const lever_torque = mass * force.z * -center_of_mass.x;
    auto const torque = center_of_mass.z * (mass * force.x) + lever_torque;
    auto const spin_velocity = torque / moment_of_inertia * step + angular_velocity;
    auto clamped = yaw_rate + spin_velocity;
    if (clamped > maximum_speed) {
        clamped = maximum_speed;
    } else if (clamped < -maximum_speed) {
        clamped = -maximum_speed;
    }
    auto const slowed = slowed_by_friction(clamped, friction * step);
    angular_velocity = slowed - yaw_rate;
    auto const rotation = slowed * step;
    angle = engine::wrap_radians(rotation + angle, false);
}

void SpinModel::brake(double step) {
    if (angular_velocity > 0) {
        angular_velocity = angular_velocity - step * lock_deceleration;
        if (angular_velocity <= 0) {
            angular_velocity = 0;
        }
    } else if (angular_velocity < 0) {
        angular_velocity = step * lock_deceleration + angular_velocity;
        if (angular_velocity >= 0) {
            angular_velocity = 0;
        }
    }
    advance_and_choose_return_direction(step);
}

void SpinModel::brake_in_spin_direction(double step) {
    if (angular_velocity >= return_speed) {
        angular_velocity = angular_velocity - step * lock_deceleration;
        if (angular_velocity <= return_speed) {
            angular_velocity = return_speed;
            lock_state = SpinLockState::returning_forward;
        }
    } else if (angular_velocity <= -return_speed) {
        angular_velocity = step * lock_deceleration + angular_velocity;
        if (angular_velocity >= -return_speed) {
            angular_velocity = -return_speed;
            lock_state = SpinLockState::returning_backward;
        }
    } else if (angular_velocity > 0) {
        lock_state = SpinLockState::returning_forward;
    } else if (angular_velocity < 0) {
        lock_state = SpinLockState::returning_backward;
    }
    advance_and_choose_return_direction(step);
}

void SpinModel::advance_and_choose_return_direction(double step) {
    angle = engine::wrap_radians(step * angular_velocity + angle, false);
    if (angular_velocity != 0) {
        return;
    }
    if (locks_forward_only) {
        if (angle == 0) {
            lock_state = SpinLockState::locked;
        } else if (angle <= PI) {
            lock_state = SpinLockState::returning_backward;
        } else {
            lock_state = SpinLockState::returning_forward;
        }
        return;
    }
    if (angle == 0 || angle == PI) {
        lock_state = SpinLockState::locked;
    } else if (angle < PI / 2) {
        lock_state = SpinLockState::returning_backward;
    } else if (angle < PI) {
        lock_state = SpinLockState::returning_forward;
    } else if (angle < 3 * PI / 2) {
        lock_state = SpinLockState::returning_backward;
    } else {
        lock_state = SpinLockState::returning_forward;
    }
}

void SpinModel::return_to_rest(double step, bool forward) {
    auto const divisor = static_cast<double>(std::max<std::uint8_t>(return_pass, 1));
    if (forward) {
        auto const limit = return_speed / divisor;
        auto const accelerated = step * lock_acceleration + angular_velocity;
        angular_velocity = accelerated > limit ? limit : accelerated;
    } else {
        auto const limit = -return_speed / divisor;
        auto const accelerated = angular_velocity - step * lock_acceleration;
        angular_velocity = accelerated < limit ? limit : accelerated;
    }
    auto const previous = angle;
    auto const advanced = step * angular_velocity + previous;
    angle = engine::wrap_radians(advanced, false);
    auto const previous_signed = engine::wrap_radians(previous, true);
    auto const advanced_signed = engine::wrap_radians(advanced, true);
    auto const crossed_zero = forward ? previous_signed < 0 && advanced_signed >= 0 : previous_signed > 0 && advanced_signed <= 0;
    if (crossed_zero) {
        lock_state = SpinLockState::settling;
        return;
    }
    if (locks_forward_only) {
        return;
    }
    auto const previous_unsigned = engine::wrap_radians(previous, false);
    auto const advanced_unsigned = engine::wrap_radians(advanced, false);
    auto const crossed_half_turn = forward ? previous_unsigned < PI && advanced_unsigned >= PI : previous_unsigned > PI && advanced_unsigned <= PI;
    if (crossed_half_turn) {
        lock_state = SpinLockState::settling;
    }
}

void SpinModel::settle(double step) {
    if (angular_velocity > 0) {
        angular_velocity = angular_velocity - step * lock_deceleration;
        if (angular_velocity <= 0) {
            angular_velocity = 0;
        }
    } else if (angular_velocity < 0) {
        angular_velocity = step * lock_deceleration + angular_velocity;
        if (angular_velocity >= 0) {
            angular_velocity = 0;
        }
    }
    angle = engine::wrap_radians(step * angular_velocity + angle, false);
    if (angular_velocity != 0) {
        return;
    }
    if (return_pass >= MAXIMUM_RETURN_PASS) {
        lock_state = SpinLockState::locked;
        return;
    }
    ++return_pass;
    lock_state = SpinLockState::braking;
}

void SpinModel::apply(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double>& spun_frame) const {
    spun_frame = frame;
    spun_frame.translate_locally(0, 0, pivot_offset);
    spun_frame.rotate_locally_around_y(angle);
}
}
