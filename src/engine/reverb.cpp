#include "engine/reverb.hpp"

#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr auto DEGREES_TO_RADIANS = 0.01745329f;
constexpr auto QUARTER_TURN = 90.0f;
constexpr auto HALF_TURN = 180.0f;
constexpr auto THREE_QUARTER_TURN = 270.0f;
constexpr std::array<float, 4> MODULATION_PHASE_OFFSETS = {
    0.0f, 1.57f, 3.14f, 4.71f};
}

void Reverb::allocate_lines(std::array<std::uint32_t, 4> const& delay_lengths) {
    for (std::size_t index = 0; index != 4; ++index) {
        auto const length = delay_lengths[index];
        lengths[index] = length;
        std::uint32_t const limit = (length + (length << 1)) >> 1;
        std::uint32_t doubling = 1;
        std::uint64_t capacity = 0;
        do {
            capacity = doubling;
            doubling <<= 1;
        } while (static_cast<std::uint32_t>(capacity) < limit);
        auto const capacity_32 = static_cast<std::uint32_t>(capacity);
        capacities[index] = capacity_32;
        masks[index] = capacity_32 - 1;
        lines[index].assign(capacity_32, 0.0f);
        write_indices[index] = 0;
        read_indices[index] = capacity_32 - length;
        read_fractions[index] = 0.0f;
        read_rates[index] = 0.0f;
        decays[index] = 0.0f;
        decay_ratios[index] = 0.0f;
        filter_coefficients[index] = 0.0f;
        if (index != 3) {
            filter_states[index] = 0.0f;
        }
    }
    modulation_phase = 0.0f;
    filter_states[3] = 0.0f;
    dry_gain = 0.0f;
    wet_gain = 0.0f;
    modulation_countdown = 0;
    modulation_period = 0;
}

void Reverb::set_decay_times(float low_time, float high_time) {
    for (std::size_t index = 0; index != 4; ++index) {
        auto const negated_length = -static_cast<float>(lengths[index]);
        auto const low_decay = std::exp2f(negated_length / low_time);
        decays[index] = low_decay;
        auto const high_decay = std::exp2f(negated_length / high_time);
        auto const ratio = high_decay / low_decay;
        decay_ratios[index] = ratio;
        auto const coefficient = (ratio + ratio) / (ratio + 1.0f);
        filter_coefficients[index] = coefficient;
        filter_coefficients_copy[index] = coefficient;
    }
}

std::array<float, 24> const& reverb_preset_scales() {
    static constexpr std::array<float, 24> SCALES = {
        0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f,
        0.70710677f, 0.70710677f, 0.70710677f, 0.70710677f, 0.5f, 0.5f, 0.5f, 0.5f,
        1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
    };
    return SCALES;
}


void Reverb::set_mixing_matrix(std::int32_t preset) {
    auto const index = static_cast<std::uint32_t>(preset);
    auto const scale = reverb_preset_scales()[index];
    static constexpr std::array<std::array<float, 16>, 24> MATRICES = {{
        {1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f},
        {-1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f},
        {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f},
        {-1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f},
        {-1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f},
        {1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f},
        {-1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f},
        {1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f},
        {0.0f, 1.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f},
        {0.0f, 1.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 0.0f, -1.0f},
        {1.0f, 0.0f, 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, -1.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, -1.0f},
        {1.0f, 0.0f, 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, -1.0f, 1.0f, 0.0f, -1.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f},
        {1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f},
        {0.9804162f, -0.12120529f, -0.12120529f, -0.09696423f, 0.09696423f, 0.9831096f, -0.12120529f, -0.09696423f, 0.12120529f, 0.09696423f, 0.9804162f, -0.12120529f, 0.12120529f, 0.09696423f, 0.09696423f, 0.9831096f},
        {0.8271972f, -0.37414432f, -0.37414432f, -0.18914746f, 0.18914746f, 0.88795406f, -0.37414432f, -0.18914746f, 0.37414432f, 0.18914746f, 0.8271972f, -0.37414432f, 0.37414432f, 0.18914746f, 0.18914746f, 0.88795406f},
        {0.4027343f, -0.7482593f, -0.51477504f, -0.11366405f, 0.11366405f, 0.6111487f, -0.7482593f, -0.23170125f, 0.51477504f, 0.11366405f, 0.4027343f, -0.7482593f, 0.7482593f, 0.23170125f, 0.11366405f, 0.6111487f},
        {-1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f},
        {-0.9804162f, 0.12120529f, 0.12120529f, 0.09696423f, -0.09696423f, -0.9831096f, 0.12120529f, 0.09696423f, -0.12120529f, -0.09696423f, -0.9804162f, 0.12120529f, -0.12120529f, -0.09696423f, -0.09696423f, -0.9831096f},
        {-0.8271972f, 0.37414432f, 0.37414432f, 0.18914746f, -0.18914746f, -0.88795406f, 0.37414432f, 0.18914746f, -0.37414432f, -0.18914746f, -0.8271972f, 0.37414432f, -0.37414432f, -0.18914746f, -0.18914746f, -0.88795406f},
        {-0.4027343f, 0.7482593f, 0.51477504f, 0.11366405f, -0.11366405f, -0.6111487f, 0.7482593f, 0.23170125f, -0.51477504f, -0.11366405f, -0.4027343f, 0.7482593f, -0.7482593f, -0.23170125f, -0.11366405f, -0.6111487f},
    }};
    auto const& matrix = MATRICES[index];
    for (std::size_t element = 0; element != 16; ++element) {
        mixing_matrix[element] = matrix[element] * scale;
    }
}

void Reverb::set_input_angles(float input_angle, float output_angle) {
    auto const first_angle = (input_angle + 0.0f) * DEGREES_TO_RADIANS;
    auto const first_cosine = std::cos(first_angle);
    input_sines[0] = std::sin(first_angle);
    auto const second_angle = (input_angle + QUARTER_TURN) * DEGREES_TO_RADIANS;
    auto const second_cosine = std::cos(second_angle);
    input_sines[1] = std::sin(second_angle);
    auto const third_angle = (input_angle + HALF_TURN) * DEGREES_TO_RADIANS;
    auto const third_cosine = std::cos(third_angle);
    input_sines[2] = std::sin(third_angle);
    auto const fourth_angle = (input_angle + THREE_QUARTER_TURN) * DEGREES_TO_RADIANS;
    input_sines[3] = std::sin(fourth_angle);
    input_cosines[0] = first_cosine;
    input_cosines[1] = second_cosine;
    input_cosines[2] = third_cosine;
    input_cosines[3] = std::cos(fourth_angle);
    constexpr float HALF = 0.5f;
    auto const output_first_angle = (output_angle + 0.0f) * DEGREES_TO_RADIANS;
    output_taps[0] = std::sin(output_first_angle) * HALF;
    output_taps[1] = std::cos(output_first_angle) * HALF;
    auto const output_second_angle = (output_angle + QUARTER_TURN) * DEGREES_TO_RADIANS;
    output_taps[2] = std::sin(output_second_angle) * HALF;
    output_taps[3] = std::cos(output_second_angle) * HALF;
    auto const output_third_angle = (output_angle + HALF_TURN) * DEGREES_TO_RADIANS;
    output_taps[4] = std::sin(output_third_angle) * HALF;
    output_taps[5] = std::cos(output_third_angle) * HALF;
    auto const output_fourth_angle = (output_angle + THREE_QUARTER_TURN) * DEGREES_TO_RADIANS;
    output_taps[6] = std::sin(output_fourth_angle) * HALF;
    output_taps[7] = std::cos(output_fourth_angle) * HALF;
}

void Reverb::set_gains(float dry, float wet) {
    dry_gain = dry;
    wet_gain = wet;
}

void Reverb::set_modulation(float frequency, float depth) {
    auto const period = saturating_truncation(frequency * 1000.0f / 6282.0f);
    read_fractions = {};
    read_rates = {};
    modulation_countdown = 0;
    modulation_period = period;
    auto const scaled_depth = propagating_minimum(depth * 0.01f, 0.49f);
    modulation_depth = period == 0 ? 0.0f : scaled_depth;
    modulation_phase = 0.0f;
}

void Reverb::update_modulation() {
    modulation_phase = modulation_phase + 1.0f;
    auto const period = static_cast<float>(modulation_countdown);
    auto const depth = modulation_depth;
    std::array<float, 4> nominal;
    std::array<float, 4> current;
    for (std::size_t index = 0; index != 4; ++index) {
        std::uint32_t const distance = (write_indices[index] + capacities[index] - read_indices[index]) & masks[index];
        current[index] = static_cast<float>(distance);
        nominal[index] = static_cast<float>(lengths[index]);
    }
    std::array<float, 4> angles;
    for (std::size_t index = 0; index != 4; ++index) {
        angles[index] = modulation_phase + MODULATION_PHASE_OFFSETS[index];
    }
    std::array<float, 4> sines;
    sines[1] = std::sin(angles[1]);
    sines[0] = std::sin(angles[0]);
    sines[2] = std::sin(angles[2]);
    sines[3] = std::sin(angles[3]);
    std::array<float, 4> rates;
    for (std::size_t index = 0; index != 4; ++index) {
        auto const modulated = sines[index] * depth + 1.0f;
        auto const target = modulated * nominal[index];
        auto const difference = target - current[index];
        rates[index] = -difference / period;
    }
    read_rates = rates;
    for (std::size_t index = 0; index != 4; ++index) {
        auto const rate = rates[index];
        auto const squared = rate * rate;
        auto const scaled = squared * 0.7f;
        auto const divisor = rate * rate + 1.0e-9f;
        auto const quotient = scaled / divisor;
        auto const factor = quotient + 1.0f;
        auto const product = decay_ratios[index] * factor;
        auto const doubled = product + product;
        auto const denominator = product + 1.0f;
        filter_coefficients[index] = doubled / denominator;
    }
}

void Reverb::process(SoundMixer::ReverbSoundBufferAdapter* buffer) {
    if (lines[0].empty()) {
        return;
    }
    auto const frame_count = buffer->get_frame_count();
    auto const stride = buffer->get_channel_count();
    auto* const left = buffer->get_first_channel();
    auto* const right = buffer->get_second_channel();
    std::uint32_t position = 0;
    for (std::uint32_t frame = 0; frame != frame_count; ++frame) {
        if (modulation_depth != 0.0f && modulation_countdown == 0) {
            modulation_countdown = modulation_period;
            update_modulation();
        }
        modulation_countdown = static_cast<std::int32_t>(static_cast<std::uint32_t>(modulation_countdown) - 1u);
        auto const offset = static_cast<std::uint64_t>(position);
        auto const input_left = left[offset];
        auto const input_right = right[offset];
        std::array<std::uint32_t, 4> indices;
        std::array<float, 4> fractions;
        for (std::size_t index = 0; index != 4; ++index) {
            auto const sum = read_rates[index] + read_fractions[index];
            auto const floored = std::floor(sum);
            auto const integer = saturating_truncation(floored);
            indices[index] = (read_indices[index] + static_cast<std::uint32_t>(integer)) & masks[index];
            fractions[index] = sum - floored;
        }
        read_fractions = fractions;
        std::array<float, 4> taps;
        for (std::size_t index = 0; index != 4; ++index) {
            auto const* line = lines[index].data();
            auto const first = line[indices[index]];
            auto const next = (indices[index] + 1) & masks[index];
            read_indices[index] = next;
            auto const difference = line[next] - first;
            taps[index] = difference * fractions[index] + first;
        }
        auto output_a = taps[1] * output_taps[2];
        output_a = taps[0] * output_taps[0] + output_a;
        output_a = taps[2] * output_taps[4] + output_a;
        output_a = taps[3] * output_taps[6] + output_a;
        auto output_b = taps[1] * output_taps[3];
        output_b = taps[0] * output_taps[1] + output_b;
        output_b = taps[2] * output_taps[5] + output_b;
        output_b = taps[3] * output_taps[7] + output_b;
        std::array<float, 4> mixed;
        for (std::size_t lane = 0; lane != 4; ++lane) {
            auto value = mixing_matrix[4 + lane] * taps[1];
            value = mixing_matrix[lane] * taps[0] + value;
            value = mixing_matrix[8 + lane] * taps[2] + value;
            value = mixing_matrix[12 + lane] * taps[3] + value;
            auto injected = input_cosines[lane] * input_right;
            injected = input_sines[lane] * input_left + injected;
            mixed[lane] = value + injected;
        }
        std::array<float, 4> states;
        for (std::size_t lane = 0; lane != 4; ++lane) {
            auto const difference = mixed[lane] - filter_states[lane];
            states[lane] = difference * filter_coefficients[lane] + filter_states[lane];
        }
        auto const written0 = decays[0] * states[0];
        auto const written1 = decays[1] * states[1];
        auto const written2 = decays[2] * states[2];
        filter_states = states;
        auto const written3 = decays[3] * states[3];
        auto const first_index = write_indices[0];
        auto const second_index = write_indices[1];
        lines[0][first_index] = written0;
        lines[1][second_index] = written1;
        auto const third_index = write_indices[2];
        auto const fourth_index = write_indices[3];
        lines[2][third_index] = written2;
        lines[3][fourth_index] = written3;
        write_indices[0] = (first_index + 1) & masks[0];
        write_indices[1] = (second_index + 1) & masks[1];
        write_indices[2] = (third_index + 1) & masks[2];
        write_indices[3] = (fourth_index + 1) & masks[3];
        auto const wet_a = wet_gain;
        auto const dry_a = dry_gain;
        auto mixed_left = input_left * dry_a;
        mixed_left = wet_a * output_a + mixed_left;
        left[offset] = mixed_left;
        auto const wet_b = wet_gain;
        auto const dry_b = dry_gain;
        auto mixed_right = input_right * dry_b;
        mixed_right = wet_b * output_b + mixed_right;
        right[offset] = mixed_right;
        position += stride;
    }
}
}
