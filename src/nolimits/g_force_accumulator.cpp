#include "nolimits/g_force_accumulator.hpp"

#include "nolimits/config.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void GForceAccumulator::reset() {
    state = GForceAccumulatorState::waiting_for_frame;
    force = {};
}

void GForceAccumulator::accumulate(engine::Matrix4x3rm<double> const& frame, double speed, float time_step, engine::Vector4<double>& result) {
    if (state == GForceAccumulatorState::waiting_for_frame) {
        previous_frame = frame;
        sample_count = 0;
        sample_index = 0;
        samples = {};
        previous_velocity = {};
        result = {};
        force = {};
        state = GForceAccumulatorState::waiting_for_velocity;
        return;
    }
    if (!(time_step > 0)) {
        result = force;
        return;
    }
    auto const step = static_cast<double>(time_step);
    auto const velocity = engine::Vector3<double>{
        .x = (frame.rows[0][3] - previous_frame.rows[0][3]) / step,
        .y = (frame.rows[1][3] - previous_frame.rows[1][3]) / step,
        .z = (frame.rows[2][3] - previous_frame.rows[2][3]) / step,
    };
    auto const velocity_change = engine::Vector3<double>{
        .x = velocity.x - previous_velocity.x,
        .y = velocity.y - previous_velocity.y,
        .z = velocity.z - previous_velocity.z,
    };
    auto const speed_change = speed - previous_velocity.w;
    previous_velocity = {.x = velocity.x, .y = velocity.y, .z = velocity.z, .w = speed};
    previous_frame = frame;
    if (state == GForceAccumulatorState::waiting_for_velocity) {
        state = GForceAccumulatorState::accumulating;
        result = {};
        force = result;
        return;
    }
    auto const& rows = frame.rows;
    auto const inverse_rotation = engine::Matrix4x3rm<double>{.rows = {{
        {rows[0][0], rows[1][0], rows[2][0], 0},
        {rows[0][1], rows[1][1], rows[2][1], 0},
        {rows[0][2], rows[1][2], rows[2][2], 0},
    }}};
    auto const local_velocity_change = inverse_rotation.rotate_vector(velocity_change);
    auto const local_gravity = inverse_rotation.rotate_vector({.x = 0, .y = -config::gravity, .z = 0});
    samples[sample_index] = {
        .x = local_gravity.x - local_velocity_change.x / step,
        .y = local_gravity.y - local_velocity_change.y / step,
        .z = local_gravity.z - local_velocity_change.z / step,
        .w = speed_change / step,
    };
    auto used_samples = std::int32_t{1};
    if (averaging) {
        if (sample_count <= 7) {
            ++sample_count;
        }
        used_samples = sample_count;
    }
    auto total = engine::Vector4<double>{};
    for (auto age = 0; age < used_samples; ++age) {
        total = samples[(sample_index + 8 - age) % 8] + total;
    }
    auto const divisor = static_cast<double>(used_samples);
    result = {.x = total.x / divisor, .y = total.y / divisor, .z = total.z / divisor, .w = total.w / divisor};
    if (averaging) {
        sample_index = (sample_index + 1) % 8;
    }
    force = result;
}
}
