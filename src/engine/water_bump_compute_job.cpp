#include "engine/water_bump_compute_job.hpp"

#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/integer_tools.hpp"
#include "engine/renderer.hpp"
#include "engine/texture.hpp"
#include "engine/tick_entity_data.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr float HALF = 0.5f;

constexpr std::uint32_t MAXIMUM_ROW_SHIFT = 0x1d;

constexpr std::int32_t TEXEL_COMPONENTS = 4;

constexpr std::int32_t WORK_TEXEL_FLOATS = 8;

constexpr std::int32_t SECOND_WORK_TEXEL = 4;

constexpr std::int32_t PIXEL_BYTES = 4;

constexpr std::array<float, 4> PIXEL_BIAS = {128.5f, 128.5f, 128.5f,
                                             0.5f};

constexpr std::array<float, 4> PIXEL_MINIMUM = {1.0f, 1.0f, 1.0f, 0.0f};

float wrapped_phase(float value) {
    return std::fmod(value, 1.0f) + 1.0f;
}

float texel_fraction(float phase, float size) {
    return std::fmod(std::fmod(phase, 1.0f) * size, 1.0f);
}

std::uint32_t floored_offset(float value) {
    return static_cast<std::uint32_t>(std::floor(value));
}

float maximum_number(float first, float second) {
    if (first != first) {
        return second;
    }
    if (second != second) {
        return first;
    }
    if (first == second) {
        return std::signbit(first) ? second : first;
    }
    return first > second ? first : second;
}

float minimum_number(float first, float second) {
    if (first != first) {
        return second;
    }
    if (second != second) {
        return first;
    }
    if (first == second) {
        return std::signbit(first) ? first : second;
    }
    return first < second ? first : second;
}
}

void WaterBumpComputeJob::run() {
    auto* const data = owner;
    auto const size = static_cast<std::uint32_t>(data->bump_size);
    ASSERT(std::has_single_bit(size));
    auto* const work = static_cast<float*>(data->work_buffer);
    auto* pixels = static_cast<std::uint8_t*>(const_cast<void*>(data->pixels));
    auto const* const source = data->source_texels;
    auto const mask = size - 1;
    auto const current_time = time;
    auto const significant_bits = static_cast<std::uint32_t>(engine::Tools::significant_bits(size));
    auto const row_shift = significant_bits - 1;
    auto const first_phase = wrapped_phase(current_time * 0.04890738f);
    auto const second_phase = wrapped_phase(current_time * -0.010395597f);
    auto const third_phase = wrapped_phase(current_time * 0.058688853f);
    auto const size_float = static_cast<float>(size);
    auto const first_fraction = texel_fraction(first_phase, size_float);
    auto const second_fraction = texel_fraction(second_phase, size_float);
    auto const third_fraction = texel_fraction(third_phase, size_float);
    if (size != 0) {
        auto const first_offset_x = mask & floored_offset(first_phase * size_float);
        auto const first_offset_y = mask & floored_offset(second_phase * size_float);
        auto const first_complement = 1.0f - first_fraction;
        auto const fourth_phase = wrapped_phase(current_time * -0.012474707f);
        auto const fourth_fraction = texel_fraction(fourth_phase, size_float);
        auto const fourth_complement = 1.0f - fourth_fraction;
        std::array<float, 4> const second_weights = {-fourth_complement, -fourth_complement, fourth_complement, fourth_complement};
        std::array<float, 4> const third_weights = {-fourth_fraction, -fourth_fraction, fourth_fraction, fourth_fraction};
        auto const second_offset_x = (mask & floored_offset(third_phase * size_float)) + mask;
        auto const second_offset_base = (mask & floored_offset(fourth_phase * size_float)) - 1;
        auto* output = work;
        for (std::uint32_t row = 0; row != size; ++row) {
            auto const first_row = ((row + first_offset_y) & mask) << row_shift;
            auto const second_row = ((second_offset_x - row) & mask) << row_shift;
            auto position = first_offset_x;
            for (auto remaining = size; remaining != 0; --remaining, ++position) {
                auto const column = position & mask;
                auto const next_column = (column + 1) & mask;
                auto const reverse_column = (second_offset_base + remaining) & mask;
                auto const next_reverse_column = (reverse_column + 1) & mask;
                auto const* const first_texel = source + static_cast<std::size_t>(column + first_row) * TEXEL_COMPONENTS;
                auto const* const second_texel = source + static_cast<std::size_t>(next_column + first_row) * TEXEL_COMPONENTS;
                auto const* const third_texel = source + static_cast<std::size_t>(reverse_column + second_row) * TEXEL_COMPONENTS;
                auto const* const fourth_texel = source + static_cast<std::size_t>(next_reverse_column + second_row) * TEXEL_COMPONENTS;
                for (std::size_t component = 0; component < TEXEL_COMPONENTS; ++component) {
                    auto const left = first_texel[component] * first_complement;
                    auto const right = second_texel[component] * first_fraction;
                    output[component] = left + right;
                }
                for (std::size_t component = 0; component < TEXEL_COMPONENTS; ++component) {
                    auto const left = third_texel[component] * second_weights[component];
                    auto const right = fourth_texel[component] * third_weights[component];
                    output[SECOND_WORK_TEXEL + component] = left + right;
                }
                output += WORK_TEXEL_FLOATS;
            }
        }
    }
    if (size == 0) {
        return;
    }
    auto const second_complement = 1.0f - second_fraction;
    auto const third_complement = 1.0f - third_fraction;
    auto const weight_next_first = second_fraction * HALF;
    auto const weight_second = third_fraction * HALF;
    auto const weight_current_first = second_complement * HALF;
    auto const weight_next_second = third_complement * HALF;
    auto const row_pixels = static_cast<std::size_t>(size) * PIXEL_BYTES;
    auto const work_row_shift = significant_bits + 2u;
    for (std::uint32_t row = 0; row != size; ++row) {
        if (row_shift > MAXIMUM_ROW_SHIFT) {
            continue;
        }
        auto const next_row = (row + 1) & mask;
        auto const current_offset = static_cast<std::size_t>(row << work_row_shift);
        auto const next_offset = static_cast<std::size_t>(next_row << work_row_shift);
        auto const* current = work + current_offset;
        auto const* next = work + next_offset;
        auto* const row_end = pixels + row_pixels;
        while (pixels != row_end) {
            std::array<float, 4> accumulated;
            for (std::size_t component = 0; component < TEXEL_COMPONENTS; ++component) {
                auto const current_first = current[component] * weight_current_first;
                auto const next_first = next[component] * weight_next_first;
                auto const first_sum = current_first + next_first;
                auto const current_second = current[SECOND_WORK_TEXEL + component] * weight_second;
                auto const next_second = next[SECOND_WORK_TEXEL + component] * weight_next_second;
                auto const second_sum = current_second + next_second;
                auto const combined = first_sum + second_sum;
                auto const biased = combined + PIXEL_BIAS[component];
                auto const lower = maximum_number(biased, PIXEL_MINIMUM[component]);
                accumulated[component] = minimum_number(lower, 255.0f);
            }
            for (std::size_t component = 0; component < TEXEL_COMPONENTS; ++component) {
                pixels[component] = static_cast<std::uint8_t>(static_cast<std::int32_t>(accumulated[component]));
            }
            pixels += PIXEL_BYTES;
            current += WORK_TEXEL_FLOATS;
            next += WORK_TEXEL_FLOATS;
        }
    }
}
}
