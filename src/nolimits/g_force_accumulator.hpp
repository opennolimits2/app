#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace nolimits {

enum class GForceAccumulatorState {
    waiting_for_frame,
    waiting_for_velocity,
    accumulating,
};

struct GForceAccumulator {
    std::array<engine::Vector4<double>, 8> samples = {};
    engine::Vector4<double> previous_velocity;
    engine::Vector4<double> force;
    engine::Matrix4x3rm<double> previous_frame;
    std::int32_t sample_index = 0;
    std::uint8_t sample_count = 0;
    GForceAccumulatorState state = GForceAccumulatorState::waiting_for_frame;
    bool averaging = false;

    void reset();
    void accumulate(engine::Matrix4x3rm<double> const& frame, double speed, float time_step, engine::Vector4<double>& result);
};

}
