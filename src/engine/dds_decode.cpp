#include "engine/dds_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

namespace {

constexpr float SCALE_FIVE_BITS = 8.225806f;
constexpr float SCALE_SIX_BITS = 4.047619f;
constexpr float ROUND_UP_BIAS = 0.5f;
constexpr std::size_t SOURCE_PIXEL_BYTES = 2;
constexpr std::size_t DESTINATION_PIXEL_BYTES = 4;
constexpr std::int32_t BLOCK_EDGE = 4;
constexpr std::size_t CHANNEL_BLOCK_BYTES = 16;
constexpr std::size_t CHANNEL_INDEX_OFFSET = 2;
constexpr std::size_t CHANNEL_INDEX_BYTES = 6;
constexpr std::size_t SECOND_CHANNEL_OFFSET = 8;
constexpr std::size_t COLOR_INDEX_OFFSET = 4;
constexpr std::size_t WIDE_COLOR_INDEX_OFFSET = 12;

std::int32_t padded_to_block_edge(std::int32_t length) {
    auto const remainder = length % BLOCK_EDGE;
    return (remainder == 0 ? 0 : BLOCK_EDGE - remainder) + length;
}

std::int32_t expand_block_color(std::uint32_t value, float scale) {
    auto const scaled = static_cast<float>(value) * scale;
    auto const biased = scaled + ROUND_UP_BIAS;
    return static_cast<std::int32_t>(biased);
}

std::int32_t expand_packed_color(std::uint32_t value, float scale) {
    auto const scaled = static_cast<float>(value) * scale;
    auto const bias = scaled < 0.0f ? -0.49999988f : ROUND_UP_BIAS;
    auto const biased = scaled + bias;
    return static_cast<std::int32_t>(biased);
}

struct Color {
    std::int32_t red = 0;
    std::int32_t green = 0;
    std::int32_t blue = 0;
};

Color decode_color_565(std::uint8_t low, std::uint8_t high) {
    std::uint32_t const packed = low | (std::uint32_t{high} << 8);
    return {.red = expand_block_color(std::uint32_t{high} >> 3, SCALE_FIVE_BITS),
            .green = expand_block_color((packed >> 5) & 0x3f, SCALE_SIX_BITS),
            .blue = expand_block_color(std::uint32_t{low} & 0x1f, SCALE_FIVE_BITS)};
}

Color third_color(Color const& first, Color const& second) {
    return {.red = (first.red + 2 * second.red) / 3, .green = (first.green + 2 * second.green) / 3, .blue = (first.blue + 2 * second.blue) / 3};
}

void store_color(std::uint8_t* pixel, Color const& color, std::uint8_t alpha) {
    pixel[0] = static_cast<std::uint8_t>(color.red);
    pixel[1] = static_cast<std::uint8_t>(color.green);
    pixel[2] = static_cast<std::uint8_t>(color.blue);
    pixel[3] = alpha;
}

std::uint64_t channel_bits(std::uint8_t const* indices) {
    std::uint64_t bits = 0;
    for (std::size_t index = 0; index != CHANNEL_INDEX_BYTES; ++index) {
        bits |= std::uint64_t{indices[index]} << (8 * index);
    }
    return bits;
}

std::array<std::int32_t, 8> channel_palette(std::int32_t first, std::int32_t second) {
    if (first > second) {
        return {first,
                second,
                (6 * first + second) / 7,
                (5 * first + 2 * second) / 7,
                (4 * first + 3 * second) / 7,
                (3 * first + 4 * second) / 7,
                (2 * first + 5 * second) / 7,
                (first + 6 * second) / 7};
    }
    return {first, second, (4 * first + second) / 5, (3 * first + 2 * second) / 5, (2 * first + 3 * second) / 5, (first + 4 * second) / 5, 0, 0xff};
}

struct BlockGrid {
    std::int32_t columns = 0;
    std::int32_t rows = 0;
    bool usable = false;
};

template <typename Decode>
void decode_blocks(BitmapSize const* size, std::uint8_t const* data, std::size_t block_bytes, Decode&& decode) {
    auto const padded_width = padded_to_block_edge(size->width);
    auto const padded_height = padded_to_block_edge(size->height);
    if (padded_height < BLOCK_EDGE || padded_width < BLOCK_EDGE) {
        return;
    }
    BlockGrid const grid = {.columns = padded_width / BLOCK_EDGE, .rows = padded_height / BLOCK_EDGE, .usable = true};
    for (std::int32_t block_row = 0; block_row != grid.rows; ++block_row) {
        std::int32_t const first_index = block_row * grid.columns;
        for (std::int32_t block_column = 0; block_column != grid.columns; ++block_column) {
            auto const* const block = data + static_cast<std::int64_t>(first_index + block_column) * static_cast<std::int64_t>(block_bytes);
            decode(block, block_column * BLOCK_EDGE, block_row * BLOCK_EDGE);
        }
    }
}

template <typename Write>
void write_block_pixels(BitmapSize const* size, std::uint8_t* destination, std::int32_t block_x, std::int32_t block_y, Write&& write) {
    for (std::int32_t row = 0; row != BLOCK_EDGE; ++row) {
        auto const y = block_y + row;
        if (y >= size->height) {
            continue;
        }
        for (std::int32_t column = 0; column != BLOCK_EDGE; ++column) {
            auto const x = block_x + column;
            if (x >= size->width) {
                continue;
            }
            auto* const pixel = destination + static_cast<std::int64_t>((y * size->width + x) * 4);
            write(pixel, row, column);
        }
    }
}

void decode_packed_555(BitmapSize const* size, std::uint8_t const* data, std::uint8_t* destination, bool alpha_bit) {
    auto const count = size->height * size->width;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* const source = data + static_cast<std::size_t>(index) * SOURCE_PIXEL_BYTES;
        auto* const pixel = destination + static_cast<std::size_t>(index) * DESTINATION_PIXEL_BYTES;
        std::uint32_t const low = source[0];
        std::uint32_t const high = source[1];
        std::uint32_t const packed = low | (high << 8);
        pixel[0] = static_cast<std::uint8_t>(expand_packed_color((high >> 2) & 0x1f, SCALE_FIVE_BITS));
        pixel[1] = static_cast<std::uint8_t>(expand_packed_color((packed >> 5) & 0x1f, SCALE_FIVE_BITS));
        pixel[2] = static_cast<std::uint8_t>(expand_packed_color(low & 0x1f, SCALE_FIVE_BITS));
        pixel[3] = alpha_bit ? ((high & 0x80) != 0 ? 0xff : 0) : 0xff;
    }
}

void decode_bgr_bytes(BitmapSize const* size, std::uint8_t const* data, std::uint8_t* destination, std::size_t source_stride, bool keep_alpha) {
    auto const count = size->height * size->width;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* const source = data + static_cast<std::size_t>(index) * source_stride;
        auto* const pixel = destination + static_cast<std::size_t>(index) * DESTINATION_PIXEL_BYTES;
        pixel[0] = source[2];
        pixel[1] = source[1];
        pixel[2] = source[0];
        pixel[3] = keep_alpha ? source[3] : 0xff;
    }
}

void decode_dxt1(BitmapSize const* size, std::uint8_t const* data, std::uint8_t* destination) {
    decode_blocks(size, data, 8, [&](std::uint8_t const* block, std::int32_t block_x, std::int32_t block_y) {
        std::uint32_t const first_packed = block[0] | (std::uint32_t{block[1]} << 8);
        std::uint32_t const second_packed = block[2] | (std::uint32_t{block[3]} << 8);
        auto const first = decode_color_565(block[0], block[1]);
        auto const second = decode_color_565(block[2], block[3]);
        std::uint32_t const bits = block[COLOR_INDEX_OFFSET] | (std::uint32_t{block[COLOR_INDEX_OFFSET + 1]} << 8) |
                                   (std::uint32_t{block[COLOR_INDEX_OFFSET + 2]} << 16) | (std::uint32_t{block[COLOR_INDEX_OFFSET + 3]} << 24);
        if (first_packed > second_packed) {
            auto const nearer_first = third_color(second, first);
            auto const nearer_second = third_color(first, second);
            write_block_pixels(size, destination, block_x, block_y, [&](std::uint8_t* pixel, std::int32_t row, std::int32_t column) {
                switch ((bits >> (row * 8 + column * 2)) & 0x3) {
                case 0:
                    store_color(pixel, first, 0xff);
                    break;
                case 1:
                    store_color(pixel, second, 0xff);
                    break;
                case 2:
                    store_color(pixel, nearer_first, 0xff);
                    break;
                default:
                    store_color(pixel, nearer_second, 0xff);
                    break;
                }
            });
            return;
        }
        Color const average = {.red = (first.red + second.red) / 2, .green = (first.green + second.green) / 2, .blue = (first.blue + second.blue) / 2};
        write_block_pixels(size, destination, block_x, block_y, [&](std::uint8_t* pixel, std::int32_t row, std::int32_t column) {
            switch ((bits >> (row * 8 + column * 2)) & 0x3) {
            case 0:
                store_color(pixel, first, 0xff);
                break;
            case 1:
                store_color(pixel, second, 0xff);
                break;
            case 2:
                store_color(pixel, average, 0xff);
                break;
            default:
                store_color(pixel, {}, 0);
                break;
            }
        });
    });
}

void store_wide_block_color(std::uint8_t* pixel, std::uint8_t const* block, std::int32_t row, std::int32_t column, Color const& first,
                            Color const& second, Color const& nearer_first, Color const& nearer_second, std::uint8_t alpha) {
    switch ((block[WIDE_COLOR_INDEX_OFFSET + static_cast<std::size_t>(row)] >> (column * 2)) & 0x3) {
    case 0:
        store_color(pixel, first, alpha);
        break;
    case 1:
        store_color(pixel, second, alpha);
        break;
    case 2:
        store_color(pixel, nearer_first, alpha);
        break;
    default:
        store_color(pixel, nearer_second, alpha);
        break;
    }
}

}

bool decode_dds_image(DDSFormat format, BitmapSize const* size, std::uint64_t data_size, std::uint8_t const* data, std::uint8_t* destination) {
    auto const expected_size = [&]() -> std::int64_t {
        switch (format) {
        case DDSFormat::bgr555:
        case DDSFormat::bgra5551:
        case DDSFormat::bgra4444:
        case DDSFormat::bgr565:
        case DDSFormat::luminance_alpha:
            return size->width * size->height * 2;
        case DDSFormat::bgrx8:
        case DDSFormat::bgra8:
            return size->width * size->height * 4;
        case DDSFormat::bgr8:
            return size->width * size->height * 3;
        case DDSFormat::dxt1:
        case DDSFormat::dxt3:
        case DDSFormat::dxt5: {
            auto const bytes = padded_to_block_edge(size->width) * padded_to_block_edge(size->height);
            return format == DDSFormat::dxt1 ? bytes / 2 : bytes;
        }
        case DDSFormat::red_green:
            return padded_to_block_edge(size->width) * padded_to_block_edge(size->height);
        default:
            return 0;
        }
    }();
    if (static_cast<std::uint64_t>(expected_size) != data_size) {
        return false;
    }
    switch (format) {
    case DDSFormat::bgr555:
        decode_packed_555(size, data, destination, false);
        break;
    case DDSFormat::bgra5551:
        decode_packed_555(size, data, destination, true);
        break;
    case DDSFormat::bgra4444: {
        auto const count = size->height * size->width;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* const source = data + static_cast<std::size_t>(index) * SOURCE_PIXEL_BYTES;
            auto* const pixel = destination + static_cast<std::size_t>(index) * DESTINATION_PIXEL_BYTES;
            std::uint32_t const low = source[0];
            std::uint32_t const high = source[1];
            pixel[0] = static_cast<std::uint8_t>((high & 0xf) * 0x11);
            pixel[1] = static_cast<std::uint8_t>((low >> 4) * 0x11);
            pixel[2] = static_cast<std::uint8_t>((low & 0xf) * 0x11);
            pixel[3] = static_cast<std::uint8_t>((high >> 4) * 0x11);
        }
        break;
    }
    case DDSFormat::bgr565: {
        auto const count = size->height * size->width;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* const source = data + static_cast<std::size_t>(index) * SOURCE_PIXEL_BYTES;
            auto* const pixel = destination + static_cast<std::size_t>(index) * DESTINATION_PIXEL_BYTES;
            std::uint32_t const low = source[0];
            std::uint32_t const high = source[1];
            std::uint32_t const packed = low | (high << 8);
            pixel[0] = static_cast<std::uint8_t>(expand_packed_color(high >> 3, SCALE_FIVE_BITS));
            pixel[1] = static_cast<std::uint8_t>(expand_packed_color((packed >> 5) & 0x3f, SCALE_SIX_BITS));
            pixel[2] = static_cast<std::uint8_t>(expand_packed_color(low & 0x1f, SCALE_FIVE_BITS));
            pixel[3] = 0xff;
        }
        break;
    }
    case DDSFormat::bgrx8:
        decode_bgr_bytes(size, data, destination, 4, false);
        break;
    case DDSFormat::bgra8:
        decode_bgr_bytes(size, data, destination, 4, true);
        break;
    case DDSFormat::bgr8:
        decode_bgr_bytes(size, data, destination, 3, false);
        break;
    case DDSFormat::dxt1:
        decode_dxt1(size, data, destination);
        break;
    case DDSFormat::dxt3:
        decode_blocks(size, data, CHANNEL_BLOCK_BYTES, [&](std::uint8_t const* block, std::int32_t block_x, std::int32_t block_y) {
            auto const first = decode_color_565(block[8], block[8 + 1]);
            auto const second = decode_color_565(block[8 + 2], block[8 + 3]);
            auto const nearer_first = third_color(second, first);
            auto const nearer_second = third_color(first, second);
            write_block_pixels(size, destination, block_x, block_y, [&](std::uint8_t* pixel, std::int32_t row, std::int32_t column) {
                std::uint32_t const alpha_byte = block[static_cast<std::size_t>(row * 2 + column / 2)];
                auto const alpha_nibble = (column & 1) == 0 ? alpha_byte & 0xf : alpha_byte >> 4;
                store_wide_block_color(pixel, block, row, column, first, second, nearer_first, nearer_second,
                                       static_cast<std::uint8_t>(alpha_nibble * 0x11));
            });
        });
        break;
    case DDSFormat::dxt5:
        decode_blocks(size, data, CHANNEL_BLOCK_BYTES, [&](std::uint8_t const* block, std::int32_t block_x, std::int32_t block_y) {
            auto const first = decode_color_565(block[8], block[8 + 1]);
            auto const second = decode_color_565(block[8 + 2], block[8 + 3]);
            auto const nearer_first = third_color(second, first);
            auto const nearer_second = third_color(first, second);
            auto const alpha_palette = channel_palette(block[0], block[1]);
            auto const alpha_bits = channel_bits(block + CHANNEL_INDEX_OFFSET);
            write_block_pixels(size, destination, block_x, block_y, [&](std::uint8_t* pixel, std::int32_t row, std::int32_t column) {
                auto const alpha_index = (alpha_bits >> (3 * (row * BLOCK_EDGE + column))) & 0x7;
                store_wide_block_color(pixel, block, row, column, first, second, nearer_first, nearer_second,
                                       static_cast<std::uint8_t>(alpha_palette[alpha_index]));
            });
        });
        break;
    case DDSFormat::luminance_alpha: {
        auto const count = size->height * size->width;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* const source = data + static_cast<std::size_t>(index) * SOURCE_PIXEL_BYTES;
            auto* const pixel = destination + static_cast<std::size_t>(index) * DESTINATION_PIXEL_BYTES;
            pixel[0] = source[0];
            pixel[1] = source[0];
            pixel[2] = source[0];
            pixel[3] = source[1];
        }
        break;
    }
    case DDSFormat::red_green:
        decode_blocks(size, data, CHANNEL_BLOCK_BYTES, [&](std::uint8_t const* block, std::int32_t block_x, std::int32_t block_y) {
            auto const red_palette = channel_palette(block[0], block[1]);
            auto const green_palette = channel_palette(block[SECOND_CHANNEL_OFFSET], block[SECOND_CHANNEL_OFFSET + 1]);
            auto const red_bits = channel_bits(block + CHANNEL_INDEX_OFFSET);
            auto const green_bits = channel_bits(block + SECOND_CHANNEL_OFFSET + CHANNEL_INDEX_OFFSET);
            write_block_pixels(size, destination, block_x, block_y, [&](std::uint8_t* pixel, std::int32_t row, std::int32_t column) {
                auto const shift = 3 * (row * BLOCK_EDGE + column);
                pixel[0] = static_cast<std::uint8_t>(red_palette[(red_bits >> shift) & 0x7]);
                pixel[1] = static_cast<std::uint8_t>(green_palette[(green_bits >> shift) & 0x7]);
                pixel[2] = 0;
                pixel[3] = 0xff;
            });
        });
        break;
    case DDSFormat::none:
        break;
    }
    return true;
}

}
