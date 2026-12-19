#pragma once

#include "engine/sound_mixer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct Reverb {
    std::array<std::vector<float>, 4> lines;
    std::array<std::uint32_t, 4> capacities;
    std::array<std::uint32_t, 4> masks;
    std::array<std::uint32_t, 4> lengths;
    std::array<std::uint32_t, 4> write_indices;
    std::array<std::uint32_t, 4> read_indices;
    std::array<float, 16> mixing_matrix;
    std::array<float, 4> input_sines;
    std::array<float, 4> input_cosines;
    std::array<float, 8> output_taps;
    std::array<float, 4> read_fractions;
    std::array<float, 4> read_rates;
    std::array<float, 4> decays;
    std::array<float, 4> decay_ratios;
    std::array<float, 4> filter_coefficients;
    std::array<float, 4> filter_states;
    float dry_gain;
    float wet_gain;
    std::int32_t modulation_countdown;
    std::int32_t modulation_period;
    float modulation_depth;
    float modulation_phase;
    std::array<float, 4> filter_coefficients_copy;

    void allocate_lines(std::array<std::uint32_t, 4> const& delay_lengths);
    void set_decay_times(float low_time, float high_time);
    void set_mixing_matrix(std::int32_t preset);
    void set_input_angles(float input_angle, float output_angle);
    void set_gains(float dry, float wet);
    void set_modulation(float frequency, float depth);
    void update_modulation();
    void process(SoundMixer::ReverbSoundBufferAdapter* buffer);
};

std::array<float, 24> const& reverb_preset_scales();


}
