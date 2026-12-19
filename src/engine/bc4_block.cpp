#include "engine/bc4_block.hpp"

#include "engine/block_compression.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {
namespace {
constexpr std::size_t BC4_PALETTE_SIZE = 8;

constexpr std::uint32_t BC4_INDEX_SHIFT = 16;
}

float Bc4Block::palette_value(std::size_t index) const {
    if (index == 0) {
        return static_cast<float>(first_red) / 255.0f;
    }
    if (index == 1) {
        return static_cast<float>(second_red) / 255.0f;
    }
    auto const first = static_cast<float>(first_red) / 255.0f;
    auto const second = static_cast<float>(second_red) / 255.0f;
    auto const weight = index - 1;
    if (first_red > second_red) {
        return (first * static_cast<float>(7 - weight) + second * static_cast<float>(weight)) / 7.0f;
    }
    if (index == 6) {
        return 0.0f;
    }
    if (index == 7) {
        return 1.0f;
    }
    return (first * static_cast<float>(5 - weight) + second * static_cast<float>(weight)) / 5.0f;
}

void Bc4Block::find_closest_indices(float const* texels) {
    std::array<float, BC4_PALETTE_SIZE> palette = {};
    for (std::size_t index = 0; index < BC4_PALETTE_SIZE; ++index) {
        palette[index] = palette_value(index);
    }
    for (std::size_t pixel = 0; pixel < BLOCK_PIXEL_COUNT; ++pixel) {
        std::size_t best_index = 0;
        auto best_delta = 100000.0f;
        for (std::size_t index = 0; index < BC4_PALETTE_SIZE; ++index) {
            auto const delta = std::fabs(palette[index] - texels[pixel]);
            if (delta < best_delta) {
                best_index = index;
                best_delta = delta;
            }
        }
        std::uint64_t bits = 0;
        std::memcpy(&bits, this, sizeof(bits));
        auto const shift = 3 * pixel + BC4_INDEX_SHIFT;
        bits &= ~(std::uint64_t{7} << shift);
        bits |= static_cast<std::uint64_t>(best_index) << shift;
        std::memcpy(this, &bits, sizeof(bits));
    }
}
}
