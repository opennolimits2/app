#include "nolimits/swing_model.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t WARM_UP_STEP_COUNT = 11;
}

void SwingModel::reset() {
    warm_up_steps = 0;
    angle = 0;
    angular_velocity = 0;
    latched_lock = true;
    force_accumulator.reset();
}

bool SwingModel::update(engine::Matrix4x3rm<double> const& frame, float time_step, bool locked, bool unlocked) {
    auto const previous_angle = angle;
    if (!(time_step >= 0x1p-22f)) {
        return angle != previous_angle;
    }
    auto force = engine::Vector4<double>{};
    auto mass_frame = frame;
    mass_frame.translate_locally(0, pivot_offset, 0);
    mass_frame.rotate_locally_around_z(angle);
    mass_frame.translate_locally(0, -pivot_offset, 0);
    mass_frame.rows[0][3] = mass_frame.rows[0][3] + 0.0;
    mass_frame.rows[1][3] = (pivot_offset - arm_length) + mass_frame.rows[1][3];
    mass_frame.rows[2][3] = mass_frame.rows[2][3] + 0.0;
    force_accumulator.accumulate(mass_frame, 0, time_step, force);
    if (warm_up_steps < WARM_UP_STEP_COUNT) {
        ++warm_up_steps;
        return angle != previous_angle;
    }
    if (unlocked) {
        latched_lock = false;
    }
    auto const step = static_cast<double>(time_step);
    if (locked || latched_lock) {
        angular_velocity = 0;
        if (angle > 0) {
            angle = angle - return_speed * step;
            if (angle < 0) {
                angle = 0;
            }
        } else if (angle < 0) {
            angle = return_speed * step + angle;
            if (angle > 0) {
                angle = 0;
            }
        }
        return angle != previous_angle;
    }
    auto const inertia = arm_length * (mass * arm_length);
    auto const lever_torque = mass * force.x * -arm_length;
    auto const torque = -(mass * force.y) * 0.0 - lever_torque;
    auto const angular_acceleration = torque / inertia;
    angular_velocity = angular_acceleration * step + angular_velocity;
    auto const damping = std::fabs(angular_velocity) * velocity_damping + constant_damping;
    if (angular_velocity > 0) {
        angular_velocity = angular_velocity - damping * step;
        if (angular_velocity < 0) {
            angular_velocity = 0;
        }
    } else if (angular_velocity < 0) {
        angular_velocity = damping * step + angular_velocity;
        if (angular_velocity > 0) {
            angular_velocity = 0;
        }
    }
    angle = angular_velocity * step + angle;
    if (angle > maximum_angle) {
        angle = maximum_angle;
        angular_velocity = 0;
    } else if (angle < -maximum_angle) {
        angle = -maximum_angle;
        angular_velocity = 0;
    }
    return angle != previous_angle;
}

void SwingModel::apply(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double>& swung_frame) const {
    swung_frame = frame;
    swung_frame.translate_locally(0, pivot_offset, 0);
    swung_frame.rotate_locally_around_z(angle);
    swung_frame.translate_locally(0, -pivot_offset, 0);
}
}
