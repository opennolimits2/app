#pragma once

#include "engine/pseudo_number_generator.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct PseudoNumberGeneratorMT19937 : PseudoNumberGenerator {
    std::int32_t index = 0;
    std::array<std::uint32_t, 624> state = {};

    explicit PseudoNumberGeneratorMT19937(std::uint32_t seed);
    std::uint32_t next() override;
    float next_fraction() override;
    std::int32_t next_integer(std::int32_t first, std::int32_t second);
};
}
