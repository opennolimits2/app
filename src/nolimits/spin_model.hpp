#pragma once

#include "nolimits/g_force_accumulator.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {

enum class SpinLockState {
    free,
    locked,
    braking,
    returning_forward,
    returning_backward,
    settling,
};

struct SpinModel {
    double mass = 0;
    double moment_of_inertia = 0;
    double maximum_speed = 0;
    double return_speed = 0;
    double lock_acceleration = 0;
    double lock_deceleration = 0;
    double friction = 0;
    double pivot_offset = 0;
    bool locks_forward_only = false;
    bool locks_in_spin_direction = false;
    double angle = 0;
    GForceAccumulator force_accumulator;
    engine::Vector3<double> center_of_mass;
    double angular_velocity = 0;
    engine::Matrix4x3rm<double> previous_chassis_frame;
    std::uint8_t warm_up_steps = 0;
    SpinLockState lock_state = SpinLockState::locked;
    std::uint8_t return_pass = 0;

    SpinModel();
    void reset();
    void update(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double> const& chassis_frame, float time_step, bool unlocked);
    void apply(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double>& spun_frame) const;

private:
    void spin_freely(engine::Vector4<double> const& force, double yaw_rate, double step);
    void brake(double step);
    void brake_in_spin_direction(double step);
    void return_to_rest(double step, bool forward);
    void settle(double step);
    void advance_and_choose_return_direction(double step);
};

}
