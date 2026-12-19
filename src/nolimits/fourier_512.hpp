#pragma once

#include "engine/fourier_complex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Fourier512 {
    std::array<std::array<engine::FourierComplex, 512>, 2> buffers;
    std::array<std::array<engine::FourierComplex, 512>, 9> twiddles;
    std::array<std::uint32_t, 512> bit_reversal;

    Fourier512();
    void transform(engine::FourierComplex const* input, engine::FourierComplex* output, std::int32_t stride, std::int32_t offset);

private:
    static void compute_twiddles(engine::FourierComplex* destination, std::int32_t count, double scale);
};

void forward_fourier_transform(engine::FourierComplex const* input, engine::FourierComplex* output, std::int32_t width, std::int32_t height);
void inverse_fourier_transform(engine::FourierComplex const* input, engine::FourierComplex* output, std::int32_t width, std::int32_t height);
}
