#pragma once

#include "nolimits/g_force_accumulator.hpp"
#include "engine/matrix.hpp"

#include <cstdint>

namespace nolimits {

struct SwingModel {
    double pivot_offset = -0.5;
    double mass = 474.0;
    double arm_length = 1.5;
    double maximum_angle = 1.5707963267948966;
    double velocity_damping = 0.5;
    double constant_damping = 0.294;
    double return_speed = 0.6283185307179586;
    double angle = 0;
    double angular_velocity = 0;
    GForceAccumulator force_accumulator;
    std::int32_t warm_up_steps = 0;
    bool latched_lock = true;

    void reset();
    bool update(engine::Matrix4x3rm<double> const& frame, float time_step, bool locked, bool unlocked);
    void apply(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double>& swung_frame) const;
};

}
