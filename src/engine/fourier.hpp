#pragma once

#include "engine/fourier_complex.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Fourier {
    std::uint32_t size = 0;
    std::uint32_t stage_count = 0;
    std::vector<std::uint32_t> bit_reversal;
    std::vector<std::vector<FourierComplex>> twiddles;
    std::vector<FourierComplex> buffer_a;
    std::vector<FourierComplex> buffer_b;

    explicit Fourier(std::uint32_t transform_size);
    void transform(FourierComplex const* input, FourierComplex* output, std::int32_t stride, std::int32_t offset);
};
}
