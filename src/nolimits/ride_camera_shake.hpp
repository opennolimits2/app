#pragma once

#include "engine/matrix.hpp"
#include "nolimits/g_force_accumulator.hpp"

namespace nolimits {
struct RideCameraShake {
    double time = 0;

    void update(float time_step, float speed, float intensity, engine::Matrix4x3rm<float>& matrix);
};
}
