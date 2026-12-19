#pragma once

#include "engine/bc4_block.hpp"
#include "engine/flags.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class BlockCompressionFlag : std::uint32_t {
    dither_color = 0x10000,
    dither_alpha = 0x20000,
    uniform = 0x40000,
};
}

template <>
inline constexpr bool is_flag_enum<engine::BlockCompressionFlag> = true;

namespace engine {
inline constexpr std::size_t BLOCK_PIXEL_COUNT = 16;

struct Bc5Block {
    Bc4Block red;
    Bc4Block green;
};

void optimize_alpha(float* low, float* high, float const* points, std::size_t steps);

void find_bc4_end_points(float const* texels, std::uint8_t& first_red, std::uint8_t& second_red);
void encode_bc4(Bc4Block* block, Vector4<float> const* colors, BlockCompressionFlag flags);
void encode_bc5(Bc5Block* block, Vector4<float> const* colors, BlockCompressionFlag flags);
}
