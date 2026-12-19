#include "engine/alpha_mask.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/material_shader.hpp"

#include <cstdint>
#include <vector>

namespace engine {
void AlphaMask::clear() {
    bits = {};
    width = 0;
    height = 0;
}

AlphaMask* AlphaMask::assign(AlphaMask const& other) {
    if (this == &other) {
        return this;
    }
    bits = other.bits;
    width = other.width;
    height = other.height;
    return this;
}

bool AlphaMask::bit(std::int32_t column, std::int32_t row) const {
    auto const index = static_cast<std::uint32_t>(width * row + column);
    return ((bits[index >> 5] >> (index & 31)) & 1) != 0;
}

void AlphaMask::assign_from_bitmap(Bitmap* bitmap) {
    clear();
    auto const bitmap_width = bitmap->size.width;
    auto const bitmap_height = bitmap->size.height;
    if (bitmap_width < 1 || bitmap_height < 1) {
        return;
    }
    auto const cell_count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(bitmap_height)) * static_cast<std::uint32_t>(bitmap_width);
    bits.assign((cell_count + 0x1f) >> 5, 0);
    width = bitmap_width;
    height = bitmap_height;
    auto const* const pixels = bitmap->pixels.get();
    for (std::int64_t row = 0; row != bitmap_height; ++row) {
        for (std::int64_t column = 0; column != bitmap_width; ++column) {
            auto const pixel = pixels[row * bitmap->size.width + column];
            auto const bit_index = static_cast<std::uint32_t>(row) * static_cast<std::uint32_t>(width) + static_cast<std::uint32_t>(column);
            auto const bit = std::uint32_t{1} << (bit_index & 31);
            auto& word = bits[bit_index >> 5];
            auto const opaque = (pixel >> 24) >= 0x80;
            word = opaque ? word | bit : word & ~bit;
        }
    }
}
}
