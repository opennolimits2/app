#include "engine/pseudo_number_generator.hpp"

#include "engine/last_error.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint64_t RANDOM_MULTIPLIER = 0x5deece66d;
constexpr std::uint64_t RANDOM_INCREMENT = 0xb;
constexpr std::uint64_t random_state_mask = 0xffffffffffff;
constexpr std::uint64_t RANDOM_HIGH_BITS_MASK = 0x1ffffff8000000;
constexpr std::uint64_t RANDOM_LOW_BITS_MASK = 0x7ffffff;
constexpr double NEGATIVE_ROUNDING_OFFSET = -0x1.ffffffffffffcp-2;
}

LinearCongruentialRandom48* random_generator() {
    return &System::current_last_error()->random;
}

void set_random_seed(std::uint32_t seed) {
    random_generator()->state = seed;
}

std::int64_t LinearCongruentialRandom48::next_bits() {
    auto const first = state * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    auto const high_bits = (first << 5) & RANDOM_HIGH_BITS_MASK;
    auto const second = first * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    state = second & random_state_mask;
    return static_cast<std::int64_t>(high_bits | ((second >> 21) & RANDOM_LOW_BITS_MASK));
}

double LinearCongruentialRandom48::next_fraction() {
    return static_cast<double>(next_bits()) / 9007199254740991.0;
}

double LinearCongruentialRandom48::next_signed_fraction() {
    return std::clamp(next_fraction() * 2.0 + -1.0, -1.0, 1.0);
}

std::int32_t LinearCongruentialRandom::next() {
    state = state * 1103515245u + 12345u;
    return static_cast<std::int32_t>((state >> 16) & MAXIMUM);
}

std::int32_t PseudoNumberGeneratorMT19937::next_integer(std::int32_t first, std::int32_t second) {
    auto minimum = first;
    auto maximum = second;
    if (second < first) {
        minimum = second;
        maximum = first;
    } else if (second == first) {
        return second;
    }
    auto const base = static_cast<double>(minimum);
    auto const span = static_cast<double>(maximum) - base;
    auto const fraction = static_cast<double>(next_fraction());
    auto const value = fraction * span + base;
    auto const rounding = !(value >= 0) ? NEGATIVE_ROUNDING_OFFSET : 0.5;
    auto const rounded = static_cast<std::int32_t>(value + rounding);
    auto const limited = rounded < maximum ? rounded : maximum;
    return minimum < rounded ? limited : minimum;
}

std::int32_t random_integer(std::int32_t first, std::int32_t second) {
    auto minimum = first;
    auto maximum = second;
    if (second < first) {
        minimum = second;
        maximum = first;
    } else if (second == first) {
        return second;
    }
    auto const fraction = random_fraction();
    auto const value = fraction * static_cast<double>(maximum) + (1.0 - fraction) * static_cast<double>(minimum);
    auto const rounding = !(value >= 0) ? NEGATIVE_ROUNDING_OFFSET : 0.5;
    auto const rounded = static_cast<std::int32_t>(value + rounding);
    auto const limited = rounded < maximum ? rounded : maximum;
    return minimum < rounded ? limited : minimum;
}

double random_fraction() {
    return random_generator()->next_fraction();
}
}
