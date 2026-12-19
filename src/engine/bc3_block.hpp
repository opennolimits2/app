#pragma once

#include "engine/bc1_block.hpp"
#include "engine/block_compression.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct Bc3Block {
    std::array<std::uint8_t, 2> alpha = {};
    std::array<std::uint8_t, 6> alpha_indices = {};
    Bc1Block color;

    void encode(Vector4<float> const* colors, BlockCompressionFlag flags);
};
}
