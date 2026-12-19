#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/g_force_accumulator.hpp"
#include "nolimits/vector3_averager.hpp"

namespace nolimits {
struct RideHeadMotion {
    Vector3Averager acceleration_history;
    engine::Vector3<float> previous_position;
    engine::Vector3<float> previous_velocity;
    engine::Vector3<float> offset_velocity;
    engine::Vector3<float> offset;
    float previous_time_step = 0;
    float pending_time = 0;
    bool reset = false;

    void update(float time_step, engine::Matrix4x3rm<float>& matrix);
};
}
