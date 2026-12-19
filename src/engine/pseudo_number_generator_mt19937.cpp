#include "engine/pseudo_number_generator_mt19937.hpp"

#include "engine/pseudo_number_generator.hpp"
#include "engine/unit_interval.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::int32_t STATE_SIZE = 624;

constexpr std::int32_t SHIFT_SIZE = 397;

constexpr std::uint32_t upper_mask = 0x80000000;

constexpr std::uint32_t lower_mask = 0x7fffffff;

constexpr std::array<std::uint32_t, 2> TWIST_MATRIX = {0, 0x9908b0df};

std::uint32_t twisted(std::uint32_t current, std::uint32_t following, std::uint32_t shifted) {
    auto mixed = (current & upper_mask) | (following & lower_mask);
    return shifted ^ (mixed >> 1) ^ TWIST_MATRIX[following & 1];
}
}

PseudoNumberGeneratorMT19937::PseudoNumberGeneratorMT19937(std::uint32_t seed) {
    state[0] = seed;
    for (std::int32_t position = 1; position < STATE_SIZE; ++position) {
        seed = 0x6c078965 * (seed ^ (seed >> 30)) + static_cast<std::uint32_t>(position);
        state[static_cast<std::size_t>(position)] = seed;
    }
    index = STATE_SIZE;
}

std::uint32_t PseudoNumberGeneratorMT19937::next() {
    if (index == STATE_SIZE) {
        for (auto position = 0; position < STATE_SIZE - SHIFT_SIZE; ++position) {
            state[position] = twisted(state[position], state[position + 1], state[position + SHIFT_SIZE]);
        }
        for (auto position = STATE_SIZE - SHIFT_SIZE; position < STATE_SIZE - 1; ++position) {
            state[position] = twisted(state[position], state[position + 1], state[position + SHIFT_SIZE - STATE_SIZE]);
        }
        state[STATE_SIZE - 1] = twisted(state[STATE_SIZE - 1], state[0], state[SHIFT_SIZE - 1]);
        index = 0;
    }
    auto value = state[index];
    index = index + 1;
    value = value ^ (value >> 11);
    value = value ^ ((value << 7) & 0x9d2c5680);
    value = value ^ ((value << 15) & 0xefc60000);
    return value ^ (value >> 18);
}

float PseudoNumberGeneratorMT19937::next_fraction() {
    return clamp_to_unit_interval(static_cast<float>(static_cast<double>(next()) / 4294967295.0));
}
}
