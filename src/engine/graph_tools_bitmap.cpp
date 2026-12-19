#include "engine/graph_tools_bitmap.hpp"

#include "engine/color.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::GraphTools {
AlphaType alpha_type(std::int32_t width, std::int32_t height, std::uint32_t const* pixels, std::int32_t pitch) {
    auto result = AlphaType::opaque;
    if (pixels == nullptr || height < 1 || width < 1) {
        return result;
    }
    auto const row_pitch = static_cast<std::uint64_t>(static_cast<std::uint32_t>(pitch));
    std::uint64_t row_offset = 0;
    for (std::uint32_t row = 0; row != static_cast<std::uint32_t>(height); ++row) {
        for (std::uint32_t column = 0; column != static_cast<std::uint32_t>(width); ++column) {
            auto const alpha = PackedColor{.channels = pixels[row_offset + column]}.alpha();
            if (alpha == 0xff) {
                continue;
            }
            if (alpha != 0) {
                return AlphaType::translucent;
            }
            result = AlphaType::binary;
        }
        row_offset += row_pitch;
    }
    return result;
}

std::int32_t mipmap_level_count(BitmapSize const& size) {
    auto width = static_cast<std::uint32_t>(size.width);
    auto height = static_cast<std::uint32_t>(size.height);
    std::int32_t levels = -1;
    bool remaining = false;
    do {
        auto const width_positive = static_cast<std::int32_t>(width) > 0;
        auto const height_positive = static_cast<std::int32_t>(height) > 0;
        remaining = width_positive || height_positive;
        width = width_positive ? width >> 1 : width;
        height = height_positive ? height >> 1 : height;
        levels = levels + 1;
    } while (remaining);
    return levels;
}

void colored_bounds(std::int32_t width, std::int32_t height, std::int32_t pitch, std::uint8_t const* pixels, BitmapRectangle& bounds) {
    bounds = {};
    if (width < 1 || height < 1) {
        return;
    }
    auto minimum_x = width;
    std::int32_t maximum_x = -1;
    auto minimum_y = height;
    std::int32_t maximum_y = -1;
    auto const row_bytes = static_cast<std::uint32_t>(pitch) * 4;
    std::uint32_t row_offset = 0;
    std::int32_t y = 0;
    do {
        auto offset = row_offset;
        for (std::uint32_t x = 0; x != static_cast<std::uint32_t>(width); ++x) {
            auto const* pixel = pixels + static_cast<std::int32_t>(offset);
            if (pixel[0] != 0 || pixel[1] != 0 || pixel[2] != 0) {
                auto const column = static_cast<std::int32_t>(x);
                minimum_x = column < minimum_x ? column : minimum_x;
                maximum_x = column > maximum_x ? column : maximum_x;
                minimum_y = y < minimum_y ? y : minimum_y;
                maximum_y = y > maximum_y ? y : maximum_y;
            }
            offset = offset + 4;
        }
        y = y + 1;
        row_offset = row_offset + row_bytes;
    } while (y != height);
    if (maximum_x < minimum_x || maximum_y < minimum_y) {
        return;
    }
    bounds = {.x = minimum_x, .y = minimum_y, .width = maximum_x - minimum_x + 1, .height = maximum_y - minimum_y + 1};
}
}
