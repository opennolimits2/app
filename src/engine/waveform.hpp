#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace engine {

using WaveformTable = std::array<float, 1024>;

struct WaveformTableStorage {
    WaveformTable sine = {};
    WaveformTable cosine = {};
    WaveformTable triangle = {};
    WaveformTable square = {};
    WaveformTable sawtooth = {};
    WaveformTable inverse_sawtooth = {};
    bool initialized = false;

    static WaveformTableStorage& instance();
};

void initialize_waveform_tables();

std::array<float const*, 5> const& waveform_tables();

float sine_from_table(float angle);

float cosine_from_table(float angle);

float evaluate_waveform(std::int32_t type, float base, float amplitude, float phase, float frequency, float time);

void texture_scale_about_center(float factor, float& scale, float& offset);

void texture_rotation_about_center(std::span<Vector4<float>, 2> rows, float speed, float time);

}
