#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/g_force_accumulator.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct RideCameraLean {
    double inverse_count = 0;
    std::array<float, 16> speeds = {};
    std::int32_t index = 0;
    std::int32_t count = 0;

    void update(float speed, engine::Vector3<float> const& look_ahead, engine::Matrix4x3rm<float>& matrix);
};
}
