#pragma once

#include <array>
#include <cstdint>

namespace engine {

struct PseudoNumberGenerator {
    virtual ~PseudoNumberGenerator() = default;
    virtual std::uint32_t next() = 0;
    virtual float next_fraction() = 0;
};

struct LinearCongruentialRandom {
    static constexpr std::int32_t MAXIMUM = 0x7fff;

    std::uint32_t state = 0;

    std::int32_t next();
};

struct LinearCongruentialRandom48 {
    std::uint64_t state = 0;

    std::int64_t next_bits();
    double next_fraction();
    double next_signed_fraction();
};

double random_fraction();
std::int32_t random_integer(std::int32_t first, std::int32_t second);
LinearCongruentialRandom48* random_generator();
void set_random_seed(std::uint32_t seed);

}
