#include "nolimits/ride_camera_shake.hpp"

#include "engine/noise.hpp"
#include "engine/runtime_exception.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"

#include <cmath>

namespace nolimits {
void RideCameraShake::update(float time_step, float speed, float intensity, engine::Matrix4x3rm<float>& matrix) {
    time = time + static_cast<double>(time_step);
    auto current = static_cast<float>(time);
    auto pitch_noise = 0.0f;
    auto yaw_noise = 0.0f;
    auto roll_noise = 0.0f;
    for (auto octave = 0; octave < 5; ++octave) {
        auto frequency = static_cast<float>(std::ldexp(1.0, octave) * static_cast<double>(1.6f));
        auto amplitude = static_cast<float>(std::pow(static_cast<double>(0.7f), octave));
        auto phase = current * frequency;
        pitch_noise = engine::perlin_noise(0, phase) * amplitude + pitch_noise;
        yaw_noise = engine::perlin_noise(phase, 0) * amplitude + yaw_noise;
        roll_noise = engine::perlin_noise(0.5f, phase) * amplitude + roll_noise;
    }
    auto squared_speed = static_cast<double>(std::min(speed * speed, 1205.6327f));
    auto strength = static_cast<double>(intensity);
    auto pitch = static_cast<float>(squared_speed * 6e-5 * strength * static_cast<double>(pitch_noise));
    auto yaw = static_cast<float>(squared_speed * 3e-5 * strength * static_cast<double>(yaw_noise));
    auto roll = static_cast<float>(squared_speed * 1e-5 * strength * static_cast<double>(roll_noise));
    matrix.rotate_locally_around_x(pitch);
    matrix.rotate_locally_around_y(yaw);
    matrix.rotate_locally_around_z(roll);
}
}
