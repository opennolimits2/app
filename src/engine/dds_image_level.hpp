#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <cstdint>

namespace engine {
struct DDSImageLevel {
    std::uint8_t const* data = nullptr;
    std::uint64_t data_size = 0;
    BitmapSize size;

    template <typename FlipBlock>
    void flip_block_compressed(std::int32_t block_shift, FlipBlock flip_block) const;
    void flip_uncompressed(std::int32_t bytes_per_pixel) const;

private:
    static std::uint8_t* at_offset(std::uint8_t* bytes, std::int32_t offset);
};
}
