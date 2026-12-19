#include "nolimits/fourier_512.hpp"
#include "engine/fourier_complex.hpp"
#include "engine/fourier.hpp"

#include "engine/collada_timer.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

using engine::Fourier;
using engine::FourierComplex;

constexpr std::int32_t TIMER_START = 1;
constexpr std::int32_t FAST_SIZE = 512;
constexpr std::uint64_t FAST_ELEMENT_COUNT = 0x40000;
constexpr auto FAST_SCALE = 0x1p-18f;
constexpr std::array<double, 4> STAGE_SCALES = {0.015625, 0.0078125, 0.00390625, 0x1p-9};
constexpr auto FIRST_TWIDDLE = std::to_array<FourierComplex>({
    {.real = 1.0f, .imaginary = 0.0f},
});
constexpr auto SECOND_TWIDDLES = std::to_array<FourierComplex>({
    {.real = 1.0f, .imaginary = 0.0f},
    {.real = 6.123234262925839e-17f, .imaginary = 1.0f},
});
constexpr auto THIRD_TWIDDLES = std::to_array<FourierComplex>({
    {.real = 1.0f, .imaginary = 0.0f},
    {.real = 0.7071067690849304f, .imaginary = 0.7071067690849304f},
    {.real = 6.123234262925839e-17f, .imaginary = 1.0f},
    {.real = -0.7071067690849304f, .imaginary = 0.7071067690849304f},
});
constexpr auto FOURTH_TWIDDLES = std::to_array<FourierComplex>({
    {.real = 1.0f, .imaginary = 0.0f},
    {.real = 0.9238795042037964f, .imaginary = 0.3826834261417389f},
    {.real = 0.7071067690849304f, .imaginary = 0.7071067690849304f},
    {.real = 0.3826834261417389f, .imaginary = 0.9238795042037964f},
    {.real = 6.123234262925839e-17f, .imaginary = 1.0f},
    {.real = -0.3826834261417389f, .imaginary = 0.9238795042037964f},
    {.real = -0.7071067690849304f, .imaginary = 0.7071067690849304f},
    {.real = -0.9238795042037964f, .imaginary = 0.3826834261417389f},
});
constexpr auto FIFTH_TWIDDLES = std::to_array<FourierComplex>({
    {.real = 1.0f, .imaginary = 0.0f},
    {.real = 0.9807852506637573f, .imaginary = 0.19509032368659973f},
    {.real = 0.9238795042037964f, .imaginary = 0.3826834261417389f},
    {.real = 0.8314695954322815f, .imaginary = 0.5555702447891235f},
    {.real = 0.7071067690849304f, .imaginary = 0.7071067690849304f},
    {.real = 0.5555702447891235f, .imaginary = 0.8314695954322815f},
    {.real = 0.3826834261417389f, .imaginary = 0.9238795042037964f},
    {.real = 0.19509032368659973f, .imaginary = 0.9807852506637573f},
    {.real = 6.123234262925839e-17f, .imaginary = 1.0f},
    {.real = -0.19509032368659973f, .imaginary = 0.9807852506637573f},
    {.real = -0.3826834261417389f, .imaginary = 0.9238795042037964f},
    {.real = -0.5555702447891235f, .imaginary = 0.8314695954322815f},
    {.real = -0.7071067690849304f, .imaginary = 0.7071067690849304f},
    {.real = -0.8314695954322815f, .imaginary = 0.5555702447891235f},
    {.real = -0.9238795042037964f, .imaginary = 0.3826834261417389f},
    {.real = -0.9807852506637573f, .imaginary = 0.19509032368659973f},
});

}

void Fourier512::compute_twiddles(engine::FourierComplex* destination, std::int32_t count, double scale) {
    for (std::int32_t index = 0; index != count; ++index) {
        auto const angle = static_cast<double>(static_cast<std::uint32_t>(index)) * engine::radians(360.0) * scale;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        destination[index] = {.real = static_cast<float>(cosine), .imaginary = static_cast<float>(sine)};
    }
}

Fourier512::Fourier512() {
    for (std::uint32_t index = 0; index != 512; ++index) {
        std::uint32_t reversed = 0;
        for (std::uint32_t bit = 0; bit != 9; ++bit) {
            reversed = (reversed << 1) | ((index >> bit) & 1u);
        }
        bit_reversal[index] = reversed;
    }
    std::ranges::copy(FIRST_TWIDDLE, twiddles[0].data());
    std::ranges::copy(SECOND_TWIDDLES, twiddles[1].data());
    std::ranges::copy(THIRD_TWIDDLES, twiddles[2].data());
    std::ranges::copy(FOURTH_TWIDDLES, twiddles[3].data());
    std::ranges::copy(FIFTH_TWIDDLES, twiddles[4].data());
    compute_twiddles(twiddles[5].data(), 32, STAGE_SCALES[0]);
    compute_twiddles(twiddles[6].data(), 64, STAGE_SCALES[1]);
    compute_twiddles(twiddles[7].data(), 128, STAGE_SCALES[2]);
    compute_twiddles(twiddles[8].data(), 256, STAGE_SCALES[3]);
}

void Fourier512::transform(FourierComplex const* input, FourierComplex* output, std::int32_t stride, std::int32_t offset) {
    auto const stride_value = static_cast<std::uint32_t>(stride);
    for (std::uint64_t index = 0; index != 512; ++index) {
        auto const source = static_cast<std::uint32_t>(bit_reversal[index] * stride_value + static_cast<std::uint32_t>(offset));
        buffers[0][index] = input[source];
    }
    FourierComplex* source = buffers[0].data();
    FourierComplex* destination = buffers[1].data();
    std::uint64_t groups = 0x100;
    std::int32_t half = 1;
    std::int32_t full = 2;
    for (std::uint64_t stage = 0; stage != 9; ++stage) {
        auto const* const table = twiddles[stage].data();
        auto const full_step = static_cast<std::int64_t>(full);
        auto const half_step = static_cast<std::int64_t>(half);
        auto* even = source;
        auto* output_first = destination;
        for (std::uint64_t group = 0; group != groups; ++group) {
            for (std::int64_t position = 0; position != half_step; ++position) {
                output_first[position] = table[position].butterfly_sum(even[half_step + position], even[position]);
            }
            for (std::int64_t position = 0; position != full_step - half_step; ++position) {
                output_first[half_step + position] = table[position].butterfly_difference(even[half_step + position], even[position]);
            }
            even += full_step;
            output_first += full_step;
        }
        std::swap(source, destination);
        groups = groups >> 1;
        full = full << 1;
        half = half << 1;
    }
    auto position = static_cast<std::uint32_t>(offset);
    for (std::uint64_t index = 0; index != 512; ++index) {
        output[position] = source[index];
        position += stride_value;
    }
}

void forward_fourier_transform(FourierComplex const* input, FourierComplex* output, std::int32_t width, std::int32_t height) {
    if (width < 1 || height < 1) {
        return;
    }
    Fourier horizontal(static_cast<std::uint32_t>(width));
    Fourier vertical(static_cast<std::uint32_t>(height));
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    std::vector<FourierComplex> buffer(static_cast<std::size_t>(count));
    auto row_offset = std::int32_t{0};
    for (auto rows = height; rows != 0; --rows) {
        horizontal.transform(input, buffer.data(), 1, row_offset);
        row_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(row_offset) + static_cast<std::uint32_t>(width));
    }
    for (std::int32_t column = 0; column != width; ++column) {
        vertical.transform(buffer.data(), output, width, column);
    }
}

void inverse_fourier_transform(FourierComplex const* input, FourierComplex* output, std::int32_t width, std::int32_t height) {
    if (width < 1 || height < 1) {
        return;
    }
    if (width == FAST_SIZE && height == FAST_SIZE) {
        Fourier512 plan;
        std::vector<FourierComplex> buffer(FAST_ELEMENT_COUNT);
        engine::ColladaTimer const timer("iFFT 512", TIMER_START, engine::LogLevel::notice);
        for (std::uint64_t index = 0; index != FAST_ELEMENT_COUNT; ++index) {
            output[index].real = input[index].imaginary;
            output[index].imaginary = input[index].real;
        }
        for (std::int32_t offset = 0; offset != 0x40000; offset += 0x200) {
            plan.transform(output, buffer.data(), 1, offset);
        }
        for (std::int32_t column = 0; column != 0x200; ++column) {
            plan.transform(buffer.data(), output, 0x200, column);
        }
        for (std::uint64_t index = 0; index != FAST_ELEMENT_COUNT; ++index) {
            auto const real = output[index].real;
            auto const imaginary = output[index].imaginary;
            output[index].real = imaginary * FAST_SCALE;
            output[index].imaginary = real * FAST_SCALE;
        }
        return;
    }
    Fourier horizontal(static_cast<std::uint32_t>(width));
    Fourier vertical(static_cast<std::uint32_t>(height));
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    std::vector<FourierComplex> buffer(static_cast<std::size_t>(count));
    engine::ColladaTimer const timer("iFFT", TIMER_START, engine::LogLevel::notice);
    if (count >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint64_t>(count); ++index) {
            output[index].real = input[index].imaginary;
            output[index].imaginary = input[index].real;
        }
    }
    auto row_offset = std::int32_t{0};
    for (auto rows = height; rows != 0; --rows) {
        horizontal.transform(output, buffer.data(), 1, row_offset);
        row_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(row_offset) + static_cast<std::uint32_t>(width));
    }
    for (std::int32_t column = 0; column != width; ++column) {
        vertical.transform(buffer.data(), output, width, column);
    }
    if (count >= 1) {
        auto const divisor = static_cast<float>(count);
        for (std::uint64_t index = 0; index != static_cast<std::uint64_t>(count); ++index) {
            auto const real = output[index].real;
            auto const imaginary = output[index].imaginary;
            output[index].real = imaginary / divisor;
            output[index].imaginary = real / divisor;
        }
    }
}

}
