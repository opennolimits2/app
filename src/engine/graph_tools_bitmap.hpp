#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/bitmap.hpp"

#include <cstdint>

namespace engine::GraphTools {

struct BitmapRectangle {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

AlphaType alpha_type(std::int32_t width, std::int32_t height, std::uint32_t const* pixels, std::int32_t pitch);
std::int32_t mipmap_level_count(BitmapSize const& size);
void colored_bounds(std::int32_t width, std::int32_t height, std::int32_t pitch, std::uint8_t const* pixels, BitmapRectangle& bounds);

}
