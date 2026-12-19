#pragma once

#include "engine/bc1_block.hpp"
#include "engine/bc2_block.hpp"
#include "engine/bc3_block.hpp"
#include "engine/bc4_block.hpp"
#include "engine/block_compression.hpp"
#include "engine/texture_image.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct BlockJobSettings {
    std::int32_t blocks_per_row = 0;
    bool aligned = false;
    std::int32_t width = 0;
    std::int32_t height = 0;
    bool bgra = false;
    std::int32_t pitch = 0;
    std::uint8_t* destination = nullptr;
    std::uint8_t const* source = nullptr;
};

template <typename Job>
void compress_texture_blocks(bool bgra, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                             TextureImage* output, bool parallel);
}
