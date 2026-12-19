#include "engine/fourier_complex.hpp"
#include "engine/fourier.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"

#include <bit>
#include <cmath>
#include <cstdint>

namespace engine {

Fourier::Fourier(std::uint32_t transform_size) : size(transform_size) {
    ASSERT(std::has_single_bit(transform_size));
    auto const value = std::log(static_cast<double>(transform_size)) / 0x1.62e42fefa39efp-1;
    auto const rounding = !(value >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const stages = static_cast<std::int32_t>(value + rounding);
    stage_count = static_cast<std::uint32_t>(stages);
    bit_reversal.resize(transform_size);
    for (std::uint64_t index = 0; index < transform_size; ++index) {
        std::uint32_t reversed = 0;
        if (stages != 0) {
            std::uint32_t remaining = static_cast<std::uint32_t>(index);
            for (std::int32_t stage = stages; stage != 0; --stage) {
                auto const next = remaining >> 1;
                reversed = (remaining & 1u) | (reversed << 1);
                remaining = next;
            }
        }
        bit_reversal[index] = reversed;
    }
    twiddles.resize(stage_count);
    std::uint32_t half_size = 1;
    for (auto& table : twiddles) {
        table.resize(half_size);
        auto const full_size = half_size << 1;
        auto const divisor = static_cast<float>(full_size);
        for (std::uint32_t index = 0; index != half_size; ++index) {
            auto const angle = static_cast<float>(index) * engine::radians(360.0f) / divisor;
            auto const sine = std::sin(angle);
            auto const cosine = std::cos(angle);
            table[index] = {.real = cosine, .imaginary = sine};
        }
        half_size = full_size;
    }
    buffer_a.resize(size);
    buffer_b.resize(size);
}

void Fourier::transform(FourierComplex const* input, FourierComplex* output, std::int32_t stride, std::int32_t offset) {
    auto const stride_value = static_cast<std::uint32_t>(stride);
    if (size != 0) {
        std::uint64_t index = 0;
        do {
            auto const source = static_cast<std::uint32_t>(bit_reversal[index] * stride_value + static_cast<std::uint32_t>(offset));
            buffer_a[index] = input[source];
            ++index;
        } while (index < size);
    }
    FourierComplex* result = buffer_a.data();
    if (stage_count != 0) {
        FourierComplex* last = buffer_a.data();
        FourierComplex* spare = buffer_b.data();
        std::uint64_t previous_groups = size;
        std::uint32_t groups = size;
        std::uint32_t half = 1;
        std::uint32_t full = 2;
        std::uint64_t stage = 0;
        std::uint32_t next_stage = 1;
        FourierComplex* destination = nullptr;
        for (;;) {
            destination = spare;
            auto* const source = last;
            previous_groups = groups;
            groups = groups >> 1;
            if (previous_groups >= 2) {
                auto const* const table = twiddles[stage].data();
                auto const group_count = groups > 1 ? groups : 1;
                if (static_cast<std::int32_t>(half) < static_cast<std::int32_t>(full)) {
                    auto const full_step = static_cast<std::int64_t>(static_cast<std::int32_t>(full));
                    auto const half_count = static_cast<std::int64_t>(static_cast<std::int32_t>(half));
                    auto const second_count = full_step - half_count;
                    auto* even = source;
                    auto* odd_second = source + half_count;
                    auto* output_first = destination;
                    auto* output_second = destination + half_count;
                    std::int32_t odd_index = static_cast<std::int32_t>(half);
                    for (std::uint64_t group = 0; group != group_count; ++group) {
                        if (static_cast<std::int32_t>(half) >= 1) {
                            std::int32_t index = odd_index;
                            std::uint64_t position = 0;
                            do {
                                auto const sum = table[position].butterfly_sum(source[index], even[position]);
                                output_first[position] = sum;
                                ++position;
                                ++index;
                            } while (position != half);
                        }
                        std::int64_t remaining = second_count;
                        std::uint64_t position = 0;
                        do {
                            auto const difference = table[position].butterfly_difference(odd_second[position], even[position]);
                            output_second[position] = difference;
                            ++position;
                            --remaining;
                        } while (remaining != 0);
                        odd_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(odd_index) + full);
                        even += full_step;
                        odd_second += full_step;
                        output_first += full_step;
                        output_second += full_step;
                    }
                } else if (static_cast<std::int32_t>(half) >= 1) {
                    auto const full_step = static_cast<std::int64_t>(static_cast<std::int32_t>(full));
                    auto* even = source;
                    auto* output_first = destination;
                    std::uint32_t odd_base = half;
                    for (std::uint64_t group = 0; group != group_count; ++group) {
                        std::uint32_t index = odd_base;
                        std::uint64_t position = 0;
                        do {
                            auto const sum = table[position].butterfly_sum(source[static_cast<std::int32_t>(index)], even[position]);
                            output_first[position] = sum;
                            ++position;
                            ++index;
                        } while (position != half);
                        odd_base += full;
                        even += full_step;
                        output_first += full_step;
                    }
                }
            }
            full = full << 1;
            half = half << 1;
            ++stage;
            auto const following = next_stage + 1;
            auto const finished = next_stage >= stage_count;
            last = destination;
            spare = source;
            next_stage = following;
            if (finished) {
                break;
            }
        }
        result = destination;
    }
    if (size != 0) {
        std::uint64_t index = 0;
        auto position = static_cast<std::uint32_t>(offset);
        do {
            output[position] = result[index];
            ++index;
            position += stride_value;
        } while (index < size);
    }
}

}
