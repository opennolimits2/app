#pragma once

#include "engine/bc1_block.hpp"
#include "engine/block_compression.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct Bc2Block {
    std::array<std::uint32_t, 2> alpha = {};
    Bc1Block color;

    void encode(Vector4<float> const* colors, BlockCompressionFlag flags);
};
}
