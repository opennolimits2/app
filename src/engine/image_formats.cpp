#include "engine/image_formats.hpp"

#include "engine/bmp_bitmap_loader_and_saver.hpp"
#include "engine/color.hpp"
#include "engine/dictionary_entry.hpp"
#include "engine/fast_atof.hpp"
#include "engine/gif_bitmap_loader_and_saver.hpp"
#include "engine/log_function.hpp"
#include "engine/targa_bitmap_loader_and_saver.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

namespace engine {
namespace {
enum class BmpResult : std::int32_t {
    success = 0,
    not_a_bitmap = 2,
    header_too_short = -1,
    truncated = -3,
    invalid_size = -4,
    invalid_header_size = -5,
    invalid_plane_count = -6,
    unsupported_bits_per_pixel = -7,
    unsupported_compression = -8,
    image_size_mismatch = -9,
    out_of_memory = -12,
};

enum class BmpCompression : std::uint32_t {
    rgb = 0,
    run_length_8 = 1,
    run_length_4 = 2,
    bit_fields = 3,
};

constexpr std::uint8_t BMP_END_OF_LINE = 0;
constexpr std::uint8_t BMP_END_OF_BITMAP = 1;
constexpr std::uint8_t BMP_DELTA = 2;
constexpr std::size_t BMP_MINIMUM_SIZE = 0x37;
constexpr std::int32_t BMP_MINIMUM_PIXEL_OFFSET = 0x36;
constexpr std::uint32_t BMP_MINIMUM_HEADER_SIZE = 0x28;

enum class TgaResult : std::int32_t {
    success = 0,
    header_too_short = -1,
    unsupported_type = -2,
    color_map_origin_not_zero = -3,
    unsupported_color_map_entry_size = -4,
    unsupported_bits_per_pixel = -5,
    invalid_descriptor = -6,
    unsupported_alpha_bits = -7,
    identifier_out_of_range = -8,
    invalid_palette_index = -126,
    invalid_size = -127,
    data_too_short = -128,
    unsupported_palette_entry_size = -255,
};
enum class TgaImageType : std::uint8_t {
    color_mapped = 1,
    true_color = 2,
    grayscale = 3,
    run_length_color_mapped = 9,
    run_length_true_color = 10,
    run_length_grayscale = 11,
};

enum class TgaColorMapType : std::uint8_t {
    absent = 0,
    present = 1,
};

constexpr std::size_t TGA_HEADER_SIZE = 0x12;
constexpr std::uint8_t TGA_MAXIMUM_DESCRIPTOR = 0x20;
constexpr std::uint8_t TGA_RUN_PACKET = 0x80;
constexpr std::uint8_t TGA_PACKET_COUNT = 0x7f;

constexpr std::uint8_t GIF_EXTENSION_INTRODUCER = 0x21;
constexpr std::uint8_t GIF_IMAGE_DESCRIPTOR = 0x2c;
constexpr std::uint8_t GIF_TRAILER = 0x3b;
constexpr std::uint8_t GIF_GRAPHIC_CONTROL_LABEL = 0xf9;
constexpr std::uint8_t GIF_INTERLACED_FLAG = 0x40;
constexpr std::uint8_t GIF_LOCAL_COLOR_TABLE_FLAG = 0x80;
constexpr std::size_t GIF_SIGNATURE_SIZE = 6;
constexpr std::size_t GIF_SCREEN_DESCRIPTOR_END = 13;
constexpr std::size_t GIF_IMAGE_DESCRIPTOR_SIZE = 10;
constexpr std::uint8_t GIF_GRAPHIC_CONTROL_SIZE = 4;
constexpr std::uint32_t GIF_MINIMUM_CODE_SIZE = 2;
constexpr std::uint32_t GIF_MAXIMUM_CODE_SIZE = 8;
constexpr std::uint32_t gif_maximum_code_bits = 12;
constexpr std::uint32_t GIF_MINIMUM_READ_BITS = 3;
constexpr std::uint32_t GIF_LAST_CODE = 0xfff;
constexpr std::size_t GIF_MAXIMUM_COMPRESSED_SIZE = 0x1ffffffe;
constexpr std::int32_t GIF_NO_PREFIX = -1;

template <typename Value>
Value read_value(std::uint8_t const* bytes) {
    Value value;
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}

struct PaletteScope {
    BitmapPalette palette;
};

struct RunLengthCursor {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t row_offset = 0;
};

struct BMPLayout {
    std::uint8_t const* data = nullptr;
    std::size_t size = 0;
    std::uint64_t pixel_start = 0;
    std::uint64_t padding = 0;
    std::uint64_t stride = 0;
    std::uint32_t image_size = 0;
    std::uint32_t bits_per_pixel = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t raw_height = 0;
    std::uint32_t palette_count = 0;
    std::uint8_t const* palette = nullptr;
    std::uint32_t red_mask = 0;
    std::uint32_t green_mask = 0;
    std::uint32_t blue_mask = 0;
    bool is_rgb565 = false;
    bool is_rgb101010 = false;

    std::uint32_t palette_color(std::uint32_t index) const;
    BmpResult finish(Bitmap* bitmap) const;
    std::optional<BmpResult> move_cursor(std::uint64_t position, RunLengthCursor& cursor, std::uint32_t* pixels) const;
    std::optional<BmpResult> write_run(std::uint8_t count, std::uint8_t value, bool four_bits, RunLengthCursor& cursor, std::uint32_t* pixels) const;
    std::optional<BmpResult> write_absolute_bytes(std::uint64_t& position, std::uint8_t count, RunLengthCursor& cursor, std::uint32_t* pixels) const;
    std::optional<BmpResult> write_absolute_nibbles(std::uint64_t& position, std::uint8_t count, RunLengthCursor& cursor, std::uint32_t* pixels) const;
    BmpResult decode_run_length(Bitmap* bitmap, bool four_bits) const;
    void decode_row(std::uint64_t& position, std::uint32_t* row) const;

private:
    static void fill_pixels(std::uint32_t* pixels, std::int64_t begin, std::int64_t end, std::uint32_t color);
};

std::uint32_t BMPLayout::palette_color(std::uint32_t index) const {
    if (index >= palette_count) {
        return 0xff000000;
    }
    auto const* entry = palette + static_cast<std::size_t>(index) * 4;
    return 0xff000000 | static_cast<std::uint32_t>(entry[0]) << 16 | static_cast<std::uint32_t>(entry[1]) << 8 | entry[2];
}

std::uint32_t opaque_blue_green_red(std::uint8_t const* bytes) {
    return 0xff000000 | static_cast<std::uint32_t>(bytes[0]) << 16 | static_cast<std::uint32_t>(bytes[1]) << 8 | bytes[2];
}

void BMPLayout::fill_pixels(std::uint32_t* pixels, std::int64_t begin, std::int64_t end, std::uint32_t color) {
    for (auto index = begin; index < end; ++index) {
        pixels[index] = color;
    }
}

BmpResult BMPLayout::finish(Bitmap* bitmap) const {
    if (raw_height < 0) {
        bitmap->flip_vertical();
    }
    return BmpResult::success;
}

std::optional<BmpResult> BMPLayout::move_cursor(std::uint64_t position, RunLengthCursor& cursor, std::uint32_t* pixels) const {
    if (position + 2 == size) {
        return BmpResult::truncated;
    }
    if (position + 3 == size) {
        return BmpResult::truncated;
    }
    auto const new_x = cursor.x + data[position + 2];
    if (new_x > width) {
        return BmpResult::truncated;
    }
    auto const new_y = cursor.y + data[position + 3];
    if (new_y > height) {
        return BmpResult::truncated;
    }
    auto const old_index = cursor.y * width + cursor.x;
    cursor.row_offset = new_y * width;
    auto const new_index = new_x + cursor.row_offset;
    if (old_index < new_index) {
        fill_pixels(pixels, old_index, new_index, palette_color(0));
    }
    cursor.x = new_x;
    cursor.y = new_y;
    return std::nullopt;
}

std::optional<BmpResult> BMPLayout::write_run(std::uint8_t count, std::uint8_t value, bool four_bits, RunLengthCursor& cursor, std::uint32_t* pixels) const {
    if (cursor.y >= height) {
        return BmpResult::truncated;
    }
    auto const remaining = static_cast<std::uint32_t>(std::max(cursor.x, width) - cursor.x);
    auto const first = static_cast<std::int64_t>(cursor.row_offset) + cursor.x;
    for (std::uint32_t index = 0; index != count; ++index) {
        auto palette_index = static_cast<std::uint32_t>(value);
        if (four_bits) {
            palette_index = (index & 1) == 0 ? static_cast<std::uint32_t>(value >> 4) : static_cast<std::uint32_t>(value & 0xf);
        }
        if (index == remaining) {
            return BmpResult::truncated;
        }
        pixels[first + index] = palette_color(palette_index);
    }
    cursor.x = cursor.x + count;
    return std::nullopt;
}

std::optional<BmpResult> BMPLayout::write_absolute_bytes(std::uint64_t& position, std::uint8_t count, RunLengthCursor& cursor, std::uint32_t* pixels) const {
    if (cursor.y >= height) {
        return BmpResult::truncated;
    }
    auto const remaining = static_cast<std::uint32_t>(std::max(cursor.x, width) - cursor.x);
    auto const first = static_cast<std::int64_t>(cursor.row_offset) + cursor.x;
    for (std::uint32_t index = 0; index != count; ++index) {
        if (position + 2 + index == size) {
            return BmpResult::truncated;
        }
        if (index == remaining) {
            return BmpResult::truncated;
        }
        pixels[first + index] = palette_color(data[position + 2 + index]);
    }
    cursor.x = cursor.x + count;
    auto next = position + 2 + count;
    if ((count & 1) != 0) {
        if (data[next] != 0) {
            return BmpResult::truncated;
        }
        next = next + 1;
    }
    position = next;
    return std::nullopt;
}

std::optional<BmpResult> BMPLayout::write_absolute_nibbles(std::uint64_t& position, std::uint8_t count, RunLengthCursor& cursor, std::uint32_t* pixels) const {
    if (cursor.y >= height) {
        return BmpResult::truncated;
    }
    auto const remaining = static_cast<std::uint32_t>(std::max(cursor.x, width) - cursor.x);
    auto const first = static_cast<std::int64_t>(cursor.row_offset) + cursor.x;
    auto source = position + 2;
    std::uint8_t packed = 0;
    for (std::uint32_t index = 0; index != count; ++index) {
        auto palette_index = static_cast<std::uint32_t>(packed & 0xf);
        if ((index & 1) == 0) {
            if (source == size) {
                return BmpResult::truncated;
            }
            packed = data[source];
            source = source + 1;
            palette_index = packed >> 4;
        }
        if (index == remaining) {
            return BmpResult::truncated;
        }
        pixels[first + index] = palette_color(palette_index);
    }
    cursor.x = cursor.x + count;
    if (((count + 1) & 2) != 0) {
        if (data[source] != 0) {
            return BmpResult::truncated;
        }
        source = source + 1;
    }
    position = source;
    return std::nullopt;
}

BmpResult BMPLayout::decode_run_length(Bitmap* bitmap, bool four_bits) const {
    if (size - pixel_start < image_size) {
        return BmpResult::truncated;
    }
    if (pixel_start == size) {
        return BmpResult::truncated;
    }
    auto* pixels = bitmap->pixels.get();
    RunLengthCursor cursor;
    auto position = pixel_start;
    while (true) {
        if (position + 1 == size) {
            return BmpResult::truncated;
        }
        auto const count = data[position];
        auto const value = data[position + 1];
        auto next = position + 2;
        std::optional<BmpResult> failure;
        if (count != 0) {
            failure = write_run(count, value, four_bits, cursor, pixels);
        } else if (value == BMP_END_OF_LINE) {
            if (cursor.y >= height) {
                failure = BmpResult::truncated;
            } else {
                if (cursor.x < width) {
                    fill_pixels(pixels, static_cast<std::int64_t>(cursor.row_offset) + cursor.x, static_cast<std::int64_t>(cursor.row_offset) + width,
                                palette_color(0));
                }
                cursor.x = 0;
                cursor.y = cursor.y + 1;
                cursor.row_offset = cursor.row_offset + width;
            }
        } else if (value == BMP_END_OF_BITMAP) {
            if (cursor.y < height) {
                auto const color = palette_color(0);
                if (cursor.x < width) {
                    fill_pixels(pixels, static_cast<std::int64_t>(cursor.row_offset) + cursor.x, static_cast<std::int64_t>(cursor.row_offset) + width, color);
                }
                for (auto row = cursor.y + 1; row < height; ++row) {
                    auto const begin = static_cast<std::int64_t>(width * (row - cursor.y) + cursor.row_offset);
                    fill_pixels(pixels, begin, begin + width, color);
                }
            }
            return finish(bitmap);
        } else if (value == BMP_DELTA) {
            failure = move_cursor(position, cursor, pixels);
            next = position + 4;
        } else if (four_bits) {
            next = position;
            failure = write_absolute_nibbles(next, value, cursor, pixels);
        } else {
            next = position;
            failure = write_absolute_bytes(next, value, cursor, pixels);
        }
        if (failure) {
            return *failure;
        }
        position = next;
        if (position == size) {
            return BmpResult::truncated;
        }
    }
}

void BMPLayout::decode_row(std::uint64_t& position, std::uint32_t* row) const {
    auto const column_count = static_cast<std::uint32_t>(width);
    switch (bits_per_pixel) {
    case 24:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            row[column] = opaque_blue_green_red(data + position);
            position = position + 3;
        }
        position = position + padding;
        return;
    case 8:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            row[column] = palette_color(data[position]);
            position = position + 1;
        }
        position = position + padding;
        return;
    case 32:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            if (is_rgb101010) {
                auto const value = read_value<std::uint32_t>(data + position);
                auto const red = value & red_mask;
                auto const green = value & green_mask;
                auto const blue = value & blue_mask;
                auto color = (blue << 14) & 0xff0000;
                color = (color & 0xffff0000) | ((green >> 5) & 0xffff);
                color = (color & 0xffffff00) | ((red >> 23) & 0xff);
                row[column] = color | 0xff000000;
            } else {
                row[column] = opaque_blue_green_red(data + position);
            }
            position = position + 4;
        }
        position = position + padding;
        return;
    case 1:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            auto const packed = data[position + (column >> 3)];
            row[column] = palette_color((packed >> (~column & 7)) & 1);
        }
        position = position + stride;
        return;
    case 4:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            auto const packed = data[position + (column >> 1)];
            auto const nibble = (column & 1) == 0 ? static_cast<std::uint32_t>(packed >> 4) : static_cast<std::uint32_t>(packed);
            row[column] = palette_color(nibble & 0xf);
        }
        position = position + stride;
        return;
    case 16:
        for (std::uint32_t column = 0; column != column_count; ++column) {
            auto const value = static_cast<std::uint32_t>(read_value<std::uint16_t>(data + position + column * 2));
            if (is_rgb565) {
                row[column] = ((value << 5) & 0xfc00) | ((value & 0x1fff) << 19) | ((value >> 8) & 0xf8) | 0xff000000;
            } else {
                row[column] = ((value << 6) & 0xf800) | ((value & 0x1fff) << 19) | ((value >> 7) & 0xf8) | 0xff000000;
            }
        }
        position = position + stride;
        return;
    default:
        return;
    }
}

std::uint32_t tga_gray(std::uint8_t gray) {
    return static_cast<std::uint32_t>(gray) * 0x010101 | 0xff000000;
}

std::uint32_t tga_gray_alpha(std::uint8_t gray, std::uint8_t alpha) {
    return static_cast<std::uint32_t>(alpha) << 24 | static_cast<std::uint32_t>(gray) << 16 | static_cast<std::uint32_t>(gray) << 8 | gray;
}

std::uint32_t tga_rgb1555(std::uint8_t low, std::uint8_t high) {
    auto const value = static_cast<std::uint32_t>(high) << 8 | low;
    auto const alpha = (value & 0x8000) != 0 ? 0xff000000 : 0;
    return alpha | (value & 0x1f) << 19 | ((value >> 5) & 0x1f) << 11 | ((value >> 10) & 0x1f) << 3;
}

std::uint32_t tga_blue_green_red_alpha(std::uint8_t const* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) << 16 | static_cast<std::uint32_t>(bytes[1]) << 8 | bytes[2] | static_cast<std::uint32_t>(bytes[3]) << 24;
}

void log_tga_descriptor(std::uint32_t bits_per_pixel, std::uint8_t descriptor) {
    log_at_level(LogLevel::detail)("TGA: nBitsPerPix == %d\n", bits_per_pixel);
    log_at_level(LogLevel::detail)("TGA: nImgDescFlag == %d\n", static_cast<std::uint32_t>(descriptor));
}

struct TGAImage;

using TGARunReader = std::optional<TgaResult> (*)(TGAImage& image, PackedColor& color);
using TGAPixelReader = std::optional<TgaResult> (*)(TGAImage& image, std::optional<std::uint32_t>& value);

struct TGAImage {
    std::uint8_t const* cursor = nullptr;
    std::size_t available = 0;
    std::uint64_t count = 0;
    std::uint32_t bits_per_pixel = 0;
    std::uint32_t alpha_bits = 0;

    void decode_true_color(std::uint32_t* pixels) const;
    void decode_gray(std::uint32_t* pixels) const;
    std::optional<TgaResult> read_palette_pixel(BitmapPalette const& palette, std::uint32_t& value);
    std::optional<TgaResult> decode_run_length_palette(BitmapPalette const& palette, std::uint32_t* pixels);
    std::optional<TgaResult> decode_run_length(TGARunReader read_run, TGAPixelReader read_pixel, std::uint32_t* pixels);
    TgaResult decode_pixels(TgaImageType image_type, std::size_t offset, std::size_t size, BitmapSize const& dimensions, BitmapPalette const& palette,
                            std::uint8_t descriptor, Bitmap* bitmap);
};

void TGAImage::decode_true_color(std::uint32_t* pixels) const {
    auto const* source = cursor;
    if (bits_per_pixel == 24) {
        for (std::uint64_t index = 0; index != count; ++index) {
            pixels[index] = opaque_blue_green_red(source);
            source = source + 3;
        }
        return;
    }
    if (bits_per_pixel == 16) {
        for (std::uint64_t index = 0; index != count; ++index) {
            pixels[index] = alpha_bits == 1 ? tga_rgb1555(source[0], source[1]) : tga_gray_alpha(source[0], source[1]);
            source = source + 2;
        }
        return;
    }
    if (bits_per_pixel == 32) {
        for (std::uint64_t index = 0; index != count; ++index) {
            pixels[index] = tga_blue_green_red_alpha(source);
            source = source + 4;
        }
    }
}

void TGAImage::decode_gray(std::uint32_t* pixels) const {
    auto const* source = cursor;
    if (bits_per_pixel != 16) {
        for (std::uint64_t index = 0; index != count; ++index) {
            pixels[index] = tga_gray(source[index]);
        }
        return;
    }
    if (alpha_bits == 8) {
        for (std::uint64_t index = 0; index != count; ++index) {
            pixels[index] = tga_gray_alpha(source[0], source[1]);
            source = source + 2;
        }
        return;
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        auto const scaled = static_cast<double>(static_cast<std::int32_t>(read_value<std::uint16_t>(source))) * 0.00390625;
        auto const rounding = scaled < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
        auto const rounded = static_cast<std::int32_t>(scaled + rounding);
        auto clamped = rounded < 0xff ? rounded : 0xff;
        clamped = clamped > 0 ? clamped : 0;
        pixels[index] = static_cast<std::uint32_t>(clamped) * 0x010101 | 0xff000000;
        source = source + 2;
    }
}

std::optional<TgaResult> TGAImage::read_palette_pixel(BitmapPalette const& palette, std::uint32_t& value) {
    if (available == 0) {
        return TgaResult::data_too_short;
    }
    auto const index = static_cast<std::uint32_t>(*cursor);
    cursor = cursor + 1;
    if (!palette.is_valid_index(index)) {
        return TgaResult::invalid_palette_index;
    }
    value = palette.color(index);
    available = available - 1;
    return std::nullopt;
}

std::optional<TgaResult> TGAImage::decode_run_length_palette(BitmapPalette const& palette, std::uint32_t* pixels) {
    PackedColor color = {.channels = 0xff000000};
    auto repeat = false;
    std::uint32_t packet = 0;
    auto next_packet = true;
    for (std::uint64_t index = 0; index != count; ++index) {
        auto value = color.channels;
        if (next_packet) {
            if (available == 0) {
                return TgaResult::data_too_short;
            }
            auto const header = *cursor;
            packet = (header & TGA_PACKET_COUNT) + 1u;
            available = available - 1;
            if ((header & TGA_RUN_PACKET) != 0) {
                if (available == 0) {
                    return TgaResult::data_too_short;
                }
                auto const color_index = static_cast<std::uint32_t>(cursor[1]);
                if (!palette.is_valid_index(color_index)) {
                    return TgaResult::invalid_palette_index;
                }
                value = palette.color(color_index);
                cursor = cursor + 2;
                available = available - 1;
                color.channels = value;
                repeat = true;
            } else {
                cursor = cursor + 1;
                if (auto const failure = read_palette_pixel(palette, value)) {
                    return failure;
                }
                repeat = false;
            }
        } else if (!repeat) {
            if (auto const failure = read_palette_pixel(palette, value)) {
                return failure;
            }
        }
        pixels[index] = value;
        packet = packet - 1;
        next_packet = packet == 0;
    }
    return std::nullopt;
}

std::optional<TgaResult> read_tga_true_color_run(TGAImage& image, PackedColor& color) {
    auto const* cursor = image.cursor;
    if (image.bits_per_pixel == 16) {
        if (image.available < 3) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 3;
        auto const low = cursor[1];
        auto const high = cursor[2];
        if (image.alpha_bits != 1) {
            color.channels = tga_gray_alpha(low, high);
        } else {
            color.set_red(static_cast<std::uint8_t>((high << 1) & 0xf8));
            color.set_green(static_cast<std::uint8_t>(((static_cast<std::uint32_t>(high) << 8 | low) >> 2) & 0xf8));
            color.set_blue(static_cast<std::uint8_t>((low & 0x1f) << 3));
            color.set_alpha(static_cast<std::uint8_t>((static_cast<std::int32_t>(static_cast<std::int8_t>(high)) >> 7) & 0xff));
        }
        image.cursor = cursor + 3;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 32) {
        if (image.available < 5) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 5;
        color.set_blue(cursor[1]);
        color.set_green(cursor[2]);
        color.set_red(cursor[3]);
        color.set_alpha(cursor[4]);
        image.cursor = cursor + 5;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 24) {
        if (image.available < 4) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 4;
        color.set_blue(cursor[1]);
        color.set_green(cursor[2]);
        color.set_red(cursor[3]);
        image.cursor = cursor + 4;
        return std::nullopt;
    }
    image.cursor = cursor + 1;
    image.available = image.available - 1;
    return std::nullopt;
}

std::optional<TgaResult> read_tga_true_color_pixel(TGAImage& image, std::optional<std::uint32_t>& value) {
    auto const* cursor = image.cursor;
    if (image.bits_per_pixel == 16) {
        if (image.available < 2) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 2;
        value = image.alpha_bits != 1 ? tga_gray_alpha(cursor[0], cursor[1]) : tga_rgb1555(cursor[0], cursor[1]);
        image.cursor = cursor + 2;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 32) {
        if (image.available < 4) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 4;
        value = tga_blue_green_red_alpha(cursor);
        image.cursor = cursor + 4;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 24) {
        if (image.available < 3) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 3;
        value = opaque_blue_green_red(cursor);
        image.cursor = cursor + 3;
    }
    return std::nullopt;
}

std::optional<TgaResult> read_tga_gray_run(TGAImage& image, PackedColor& color) {
    auto const* cursor = image.cursor;
    if (image.bits_per_pixel == 8) {
        if (image.available - 1 == 0) {
            return TgaResult::data_too_short;
        }
        color.set_blue(cursor[1]);
        color.set_green(cursor[1]);
        color.set_red(cursor[1]);
        image.cursor = cursor + 2;
        image.available = image.available - 2;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 16) {
        if (image.available < 3) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 3;
        color.set_blue(cursor[1]);
        color.set_green(cursor[1]);
        color.set_red(cursor[1]);
        color.set_alpha(cursor[2]);
        image.cursor = cursor + 3;
        return std::nullopt;
    }
    image.cursor = cursor + 1;
    image.available = image.available - 1;
    return std::nullopt;
}

std::optional<TgaResult> read_tga_gray_pixel(TGAImage& image, std::optional<std::uint32_t>& value) {
    auto const* cursor = image.cursor;
    if (image.bits_per_pixel == 8) {
        if (image.available == 0) {
            return TgaResult::data_too_short;
        }
        value = tga_gray(cursor[0]);
        image.cursor = cursor + 1;
        image.available = image.available - 1;
        return std::nullopt;
    }
    if (image.bits_per_pixel == 16) {
        if (image.available < 2) {
            return TgaResult::data_too_short;
        }
        image.available = image.available - 2;
        value = tga_gray_alpha(cursor[0], cursor[1]);
        image.cursor = cursor + 2;
    }
    return std::nullopt;
}

std::optional<TgaResult> TGAImage::decode_run_length(TGARunReader read_run, TGAPixelReader read_pixel, std::uint32_t* pixels) {
    PackedColor color = {.channels = 0xff000000};
    auto repeat = false;
    std::uint32_t packet = 0;
    auto next_packet = true;
    for (std::uint64_t index = 0; index != count; ++index) {
        auto read_raw = !repeat;
        if (next_packet) {
            if (available == 0) {
                return TgaResult::data_too_short;
            }
            auto const header = *cursor;
            packet = (header & TGA_PACKET_COUNT) + 1u;
            read_raw = (header & TGA_RUN_PACKET) == 0;
            if (!read_raw) {
                if (auto const failure = read_run(*this, color)) {
                    return failure;
                }
            } else {
                cursor = cursor + 1;
                available = available - 1;
            }
        }
        if (read_raw) {
            std::optional<std::uint32_t> value;
            if (auto const failure = read_pixel(*this, value)) {
                return failure;
            }
            if (value) {
                pixels[index] = *value;
            }
            repeat = false;
        } else {
            pixels[index] = color.channels;
            repeat = true;
        }
        packet = packet - 1;
        next_packet = packet == 0;
    }
    return std::nullopt;
}

TgaResult finish_tga(Bitmap* bitmap, std::uint8_t descriptor) {
    if ((descriptor & 0x20) != 0) {
        bitmap->flip_vertical();
    }
    if ((descriptor & 0x10) != 0) {
        bitmap->flip_horizontal();
    }
    return TgaResult::success;
}

TgaResult TGAImage::decode_pixels(TgaImageType image_type, std::size_t offset, std::size_t size, BitmapSize const& dimensions, BitmapPalette const& palette,
                                  std::uint8_t descriptor, Bitmap* bitmap) {
    switch (image_type) {
    case TgaImageType::color_mapped: {
        if (offset + count > size) {
            return TgaResult::data_too_short;
        }
        bitmap->set_size(dimensions);
        auto* pixels = bitmap->pixels.get();
        for (std::uint64_t index = 0; index != count; ++index) {
            auto const color_index = static_cast<std::uint32_t>(cursor[index]);
            if (!palette.is_valid_index(color_index)) {
                return TgaResult::invalid_palette_index;
            }
            pixels[index] = palette.color(color_index);
        }
        return finish_tga(bitmap, descriptor);
    }
    case TgaImageType::true_color: {
        auto end = offset;
        if (bits_per_pixel == 24) {
            end = end + count * 3;
        } else if (bits_per_pixel == 16) {
            end = end + count * 2;
        } else if (bits_per_pixel == 32) {
            end = end + count * 4;
        }
        if (end > size) {
            return TgaResult::data_too_short;
        }
        bitmap->set_size(dimensions);
        decode_true_color(bitmap->pixels.get());
        return finish_tga(bitmap, descriptor);
    }
    case TgaImageType::grayscale:
        bitmap->set_size(dimensions);
        decode_gray(bitmap->pixels.get());
        return finish_tga(bitmap, descriptor);
    case TgaImageType::run_length_color_mapped:
    case TgaImageType::run_length_true_color:
    case TgaImageType::run_length_grayscale: {
        bitmap->set_size(dimensions);
        if (offset >= size) {
            return TgaResult::data_too_short;
        }
        available = size - offset;
        std::optional<TgaResult> failure;
        if (image_type == TgaImageType::run_length_color_mapped) {
            failure = decode_run_length_palette(palette, bitmap->pixels.get());
        } else if (image_type == TgaImageType::run_length_true_color) {
            failure = decode_run_length(&read_tga_true_color_run, &read_tga_true_color_pixel, bitmap->pixels.get());
        } else {
            failure = decode_run_length(&read_tga_gray_run, &read_tga_gray_pixel, bitmap->pixels.get());
        }
        if (failure) {
            return *failure;
        }
        return finish_tga(bitmap, descriptor);
    }
    default:
        return TgaResult::identifier_out_of_range;
    }
}

TgaResult decode_tga(std::uint8_t const* data, std::size_t size, Bitmap* bitmap, BitmapPalette& palette) {
    if (size < TGA_HEADER_SIZE) {
        return TgaResult::header_too_short;
    }
    auto const image_type = static_cast<TgaImageType>(data[2]);
    auto const supported_type = (image_type >= TgaImageType::color_mapped && image_type <= TgaImageType::grayscale) ||
                                (image_type >= TgaImageType::run_length_color_mapped && image_type <= TgaImageType::run_length_grayscale);
    if (!supported_type) {
        log_at_level(LogLevel::detail)("TGA type: %d\n", static_cast<std::uint32_t>(image_type));
        return TgaResult::unsupported_type;
    }
    if (read_value<std::uint16_t>(data + 3) != 0) {
        return TgaResult::color_map_origin_not_zero;
    }
    auto const identifier_length = data[0];
    auto const color_map_type = static_cast<TgaColorMapType>(data[1]);
    auto const color_map_length = static_cast<std::uint32_t>(read_value<std::uint16_t>(data + 5));
    auto const color_map_entry_size = data[7];
    if (color_map_type != TgaColorMapType::absent && color_map_entry_size != 24) {
        return TgaResult::unsupported_color_map_entry_size;
    }
    auto const width = read_value<std::uint16_t>(data + 0xc);
    if (width == 0) {
        return TgaResult::invalid_size;
    }
    auto const height = read_value<std::uint16_t>(data + 0xe);
    if (height == 0) {
        return TgaResult::invalid_size;
    }
    BitmapSize const dimensions = {.width = width, .height = height};
    if (!dimensions.is_valid(false)) {
        return TgaResult::invalid_size;
    }
    auto bits_per_pixel = static_cast<std::uint32_t>(data[0x10]);
    if (image_type == TgaImageType::color_mapped || image_type == TgaImageType::true_color || image_type == TgaImageType::run_length_color_mapped ||
        image_type == TgaImageType::run_length_true_color) {
        if (bits_per_pixel != 8 && bits_per_pixel != 16 && bits_per_pixel != 24 && bits_per_pixel != 32) {
            log_at_level(LogLevel::detail)("Bits Per Pix == %d, Use Pal == %d\n", bits_per_pixel, static_cast<std::uint32_t>(color_map_type));
            return TgaResult::unsupported_bits_per_pixel;
        }
        if (bits_per_pixel == 8 && color_map_type == TgaColorMapType::absent) {
            log_at_level(LogLevel::detail)("Bits Per Pix == %d, Use Pal == %d\n", 8u, 0u);
            return TgaResult::unsupported_bits_per_pixel;
        }
    } else if (bits_per_pixel != 8 && bits_per_pixel != 16) {
        log_at_level(LogLevel::detail)("Unknown TGA format: type=%d bitsperpix=%d\n", static_cast<std::uint32_t>(image_type), bits_per_pixel);
        return TgaResult::unsupported_bits_per_pixel;
    }
    auto const descriptor = data[0x11];
    auto const alpha_bits = static_cast<std::uint32_t>(descriptor & 0xf);
    if (descriptor > TGA_MAXIMUM_DESCRIPTOR || (alpha_bits != 0 && alpha_bits != 1 && alpha_bits != 8)) {
        log_tga_descriptor(bits_per_pixel, descriptor);
        return TgaResult::invalid_descriptor;
    }
    if (bits_per_pixel == 24) {
        if (alpha_bits != 0) {
            if (alpha_bits != 8) {
                log_tga_descriptor(24, descriptor);
                return TgaResult::unsupported_alpha_bits;
            }
            bits_per_pixel = 32;
        }
    } else if (bits_per_pixel == 16 && alpha_bits != 1 && alpha_bits != 8) {
        log_tga_descriptor(16, descriptor);
        return TgaResult::unsupported_alpha_bits;
    }
    auto offset = static_cast<std::size_t>(identifier_length) + TGA_HEADER_SIZE;
    if (offset > size) {
        return TgaResult::identifier_out_of_range;
    }
    auto const* cursor = data + TGA_HEADER_SIZE + identifier_length;
    if (color_map_length != 0) {
        if (color_map_entry_size != 24) {
            return TgaResult::unsupported_palette_entry_size;
        }
        palette.resize(color_map_length);
        offset = offset + static_cast<std::size_t>(color_map_length) * 3;
        if (offset > size) {
            return TgaResult::data_too_short;
        }
        PackedColor color;
        color.set_alpha(0xff);
        for (std::uint32_t index = 0; index != color_map_length; ++index) {
            color.set_blue(cursor[0]);
            color.set_green(cursor[1]);
            color.set_red(cursor[2]);
            palette.set_entry(index, color.channels, 0);
            cursor = cursor + 3;
        }
    }
    TGAImage image = {
        .cursor = cursor,
        .count = static_cast<std::uint64_t>(height) * width,
        .bits_per_pixel = bits_per_pixel,
        .alpha_bits = alpha_bits,
    };
    return image.decode_pixels(image_type, offset, size, dimensions, palette, descriptor, bitmap);
}

std::uint32_t gif_color(std::uint8_t const* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | static_cast<std::uint32_t>(bytes[1]) << 8 | static_cast<std::uint32_t>(bytes[2]) << 16 | 0xff000000;
}

struct GIFFrame {
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t const* palette = nullptr;
};

struct GIFDecoder {
    Bitmap* bitmap = nullptr;
    std::uint32_t screen_width = 0;
    std::uint32_t screen_height = 0;
    std::uint8_t const* cursor = nullptr;
    std::size_t remaining = 0;
    std::array<std::uint32_t, 256> global_palette = {};
    std::array<std::uint32_t, 256> local_palette = {};
    GIF::Transparency transparency;
    std::vector<std::uint8_t> compressed;
    std::vector<std::uint8_t> indices;

    std::optional<GifResult> skip_extension();
    void draw_pass(GIFFrame const& frame, std::uint32_t first_row, std::uint32_t step, std::size_t& index);
    void draw_frame(GIFFrame const& frame, std::uint8_t image_flags);
    std::optional<GifResult> decode_image();
    GifResult decode_blocks();
};

std::optional<GifResult> GIFDecoder::skip_extension() {
    if (remaining - 1 == 0) {
        return GifResult::truncated;
    }
    auto available = remaining - 2;
    auto const* block = cursor + 2;
    if (cursor[1] == GIF_GRAPHIC_CONTROL_LABEL) {
        if (available == 0) {
            return GifResult::truncated;
        }
        if (cursor[2] != GIF_GRAPHIC_CONTROL_SIZE || remaining - 3 < GIF_GRAPHIC_CONTROL_SIZE) {
            return GifResult::truncated;
        }
        transparency.index = cursor[6];
        transparency.enabled = (cursor[3] & 1) != 0;
        available = remaining - 7;
        block = cursor + 7;
    }
    std::uint8_t length = 0;
    do {
        if (available == 0) {
            return GifResult::truncated;
        }
        length = *block;
        if (available - 1 < length) {
            return GifResult::truncated;
        }
        available = available - 1 - length;
        block = block + length + 1;
    } while (length != 0);
    cursor = block;
    remaining = available;
    return std::nullopt;
}

void GIFDecoder::draw_pass(GIFFrame const& frame, std::uint32_t first_row, std::uint32_t step, std::size_t& index) {
    auto row = first_row;
    do {
        auto const y = static_cast<std::int32_t>(row + frame.top);
        auto x = static_cast<std::int32_t>(frame.left);
        for (auto column = frame.width; column != 0; --column) {
            GIF::set_pixel(bitmap, x, y, indices[index], frame.palette, &transparency);
            index = index + 1;
            x = x + 1;
        }
        row = row + step;
    } while (row < frame.height);
}

void GIFDecoder::draw_frame(GIFFrame const& frame, std::uint8_t image_flags) {
    std::size_t index = 0;
    if ((image_flags & GIF_INTERLACED_FLAG) == 0) {
        draw_pass(frame, 0, 1, index);
        return;
    }
    draw_pass(frame, 0, 8, index);
    if (frame.height >= 5) {
        draw_pass(frame, 4, 8, index);
    }
    if (frame.height >= 3) {
        draw_pass(frame, 2, 4, index);
    }
    if (frame.height >= 2) {
        draw_pass(frame, 1, 2, index);
    }
}

std::optional<GifResult> GIFDecoder::decode_image() {
    auto const* descriptor = cursor;
    if (remaining < GIF_IMAGE_DESCRIPTOR_SIZE) {
        return GifResult::truncated;
    }
    auto available = remaining - GIF_IMAGE_DESCRIPTOR_SIZE;
    GIFFrame frame = {.width = read_value<std::uint16_t>(descriptor + 5)};
    if (frame.width == 0) {
        return GifResult::invalid_size;
    }
    frame.height = read_value<std::uint16_t>(descriptor + 7);
    if (frame.height == 0) {
        return GifResult::invalid_size;
    }
    frame.left = read_value<std::uint16_t>(descriptor + 1);
    if (frame.left >= screen_width) {
        return GifResult::invalid_size;
    }
    frame.top = read_value<std::uint16_t>(descriptor + 3);
    if (frame.top >= screen_height) {
        return GifResult::invalid_size;
    }
    if (frame.width + frame.left > screen_width) {
        return GifResult::invalid_size;
    }
    if (frame.height + frame.top > screen_height) {
        return GifResult::invalid_size;
    }
    auto const image_flags = descriptor[9];
    auto const* block = descriptor + GIF_IMAGE_DESCRIPTOR_SIZE;
    frame.palette = global_palette.data();
    if ((image_flags & GIF_LOCAL_COLOR_TABLE_FLAG) != 0) {
        auto const count = std::uint64_t{2} << (image_flags >> 5);
        auto const table_size = count * 3;
        if (available < table_size) {
            return GifResult::truncated;
        }
        available = available - table_size;
        for (std::uint64_t index = 0; index != count; ++index) {
            local_palette[index] = gif_color(block + index * 3);
        }
        block = block + table_size;
        frame.palette = local_palette.data();
    }
    if (available == 0) {
        return GifResult::truncated;
    }
    auto const minimum_code_size = static_cast<std::uint32_t>(*block);
    if (minimum_code_size < GIF_MINIMUM_CODE_SIZE || minimum_code_size > GIF_MAXIMUM_CODE_SIZE) {
        return GifResult::invalid_code_size;
    }
    available = available - 1;
    block = block + 1;
    while (true) {
        if (available == 0) {
            return GifResult::truncated;
        }
        auto const length = *block;
        auto const after_length = available - 1;
        if (after_length < length) {
            return GifResult::truncated;
        }
        block = block + 1;
        if (length == 0) {
            remaining = after_length;
            break;
        }
        available = after_length - length;
        for (std::uint32_t copied = 0; copied != length; ++copied) {
            compressed.push_back(*block);
            block = block + 1;
        }
    }
    cursor = block;
    indices.clear();
    auto const status = GIF::decompress(compressed.data(), compressed.size(), minimum_code_size, &indices);
    if (status != GifResult::success) {
        return status;
    }
    if (indices.size() != static_cast<std::uint64_t>(frame.width) * frame.height) {
        return GifResult::invalid_code;
    }
    draw_frame(frame, image_flags);
    transparency = {};
    compressed.clear();
    return std::nullopt;
}

GifResult GIFDecoder::decode_blocks() {
    if (remaining == 0) {
        return GifResult::success;
    }
    while (true) {
        auto const introducer = *cursor;
        std::optional<GifResult> failure;
        if (introducer == GIF_EXTENSION_INTRODUCER) {
            failure = skip_extension();
        } else if (introducer == GIF_IMAGE_DESCRIPTOR) {
            failure = decode_image();
        } else if (introducer != GIF_TRAILER) {
            return GifResult::unknown_block;
        } else {
            return remaining - 1 == 0 ? GifResult::success : GifResult::truncated;
        }
        if (failure) {
            return *failure;
        }
        if (remaining == 0) {
            return GifResult::success;
        }
    }
}
}

std::int32_t GIF::DictionaryEntry::root_code(DictionaryEntry const* dictionary, std::int32_t code) {
    auto current = code;
    while (dictionary[current].prefix != GIF_NO_PREFIX) {
        current = dictionary[current].prefix;
    }
    return current;
}

namespace {
BmpResult decode_bmp(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) {
    bitmap->clear();
    if (size < BMP_MINIMUM_SIZE) {
        return BmpResult::header_too_short;
    }
    if (data[0] != 'B' || data[1] != 'M') {
        return BmpResult::not_a_bitmap;
    }
    if (static_cast<std::uint64_t>(static_cast<std::int64_t>(read_value<std::int32_t>(data + 2))) != size) {
        return BmpResult::truncated;
    }
    auto const pixel_offset = read_value<std::int32_t>(data + 0xa);
    if (pixel_offset < BMP_MINIMUM_PIXEL_OFFSET) {
        return BmpResult::truncated;
    }
    auto const header_size = read_value<std::uint32_t>(data + 0xe);
    if (header_size < BMP_MINIMUM_HEADER_SIZE || header_size >= static_cast<std::uint32_t>(pixel_offset)) {
        return BmpResult::invalid_header_size;
    }
    auto const width = read_value<std::int32_t>(data + 0x12);
    if (width < 0) {
        return BmpResult::invalid_size;
    }
    auto const raw_height = read_value<std::int32_t>(data + 0x16);
    auto const height = raw_height < 0 ? static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(raw_height)) : raw_height;
    BitmapSize const dimensions = {.width = width, .height = height};
    if (!dimensions.is_valid(false)) {
        return BmpResult::invalid_size;
    }
    if (read_value<std::uint16_t>(data + 0x1a) != 1) {
        return BmpResult::invalid_plane_count;
    }
    auto const bits_per_pixel = static_cast<std::uint32_t>(read_value<std::uint16_t>(data + 0x1c));
    switch (bits_per_pixel) {
    case 1:
    case 4:
    case 8:
    case 16:
    case 24:
    case 32:
        break;
    default:
        return BmpResult::unsupported_bits_per_pixel;
    }
    auto const compression = static_cast<BmpCompression>(read_value<std::uint32_t>(data + 0x1e));
    if (compression > BmpCompression::bit_fields) {
        return BmpResult::unsupported_compression;
    }
    if ((compression == BmpCompression::run_length_4 && bits_per_pixel != 4) || (bits_per_pixel != 8 && compression == BmpCompression::run_length_8)) {
        return BmpResult::unsupported_compression;
    }
    auto const row_bits = static_cast<std::uint64_t>(bits_per_pixel) * static_cast<std::uint32_t>(width);
    auto const row_bytes = (row_bits + 7) / 8;
    auto const padding = static_cast<std::uint64_t>((0u - static_cast<std::uint32_t>(row_bytes)) & 3);
    BMPLayout layout = {
        .data = data,
        .size = size,
        .pixel_start = static_cast<std::uint32_t>(pixel_offset),
        .padding = padding,
        .stride = padding + row_bytes,
        .image_size = read_value<std::uint32_t>(data + 0x22),
        .bits_per_pixel = bits_per_pixel,
        .width = width,
        .height = height,
        .raw_height = raw_height,
    };
    if (compression == BmpCompression::rgb || compression == BmpCompression::bit_fields) {
        auto const total = layout.stride * static_cast<std::uint32_t>(height);
        if (total > size - layout.pixel_start) {
            return BmpResult::truncated;
        }
        if (layout.image_size != 0 && total != layout.image_size) {
            return BmpResult::image_size_mismatch;
        }
    }
    layout.palette_count = read_value<std::uint32_t>(data + 0x2e);
    if (layout.palette_count == 0) {
        if (bits_per_pixel == 1) {
            layout.palette_count = 2;
        } else if (bits_per_pixel == 4) {
            layout.palette_count = 16;
        } else if (bits_per_pixel == 8) {
            layout.palette_count = 256;
        }
    }
    auto palette_offset = static_cast<std::uint64_t>(header_size) + 0xe;
    if (compression == BmpCompression::bit_fields) {
        palette_offset = static_cast<std::uint64_t>(header_size) + 0x1a;
        if (palette_offset > layout.pixel_start) {
            return BmpResult::truncated;
        }
        auto const* masks = data + header_size;
        layout.red_mask = read_value<std::uint32_t>(masks + 0xe);
        layout.green_mask = read_value<std::uint32_t>(masks + 0x12);
        layout.blue_mask = read_value<std::uint32_t>(masks + 0x16);
        layout.is_rgb565 = bits_per_pixel == 16 && layout.red_mask == 0xf800 && layout.green_mask == 0x7e0 && layout.blue_mask == 0x1f;
        layout.is_rgb101010 = bits_per_pixel == 32 && layout.red_mask == 0x7fe00000 && layout.green_mask == 0x1ffc00 && layout.blue_mask == 0x3ff;
    }
    if (palette_offset + static_cast<std::uint64_t>(layout.palette_count) * 4 > layout.pixel_start) {
        return BmpResult::truncated;
    }
    bitmap->set_size(dimensions);
    if (bitmap->pixels == nullptr) {
        return BmpResult::out_of_memory;
    }
    layout.palette = data + palette_offset;
    if (compression == BmpCompression::run_length_8) {
        return layout.decode_run_length(bitmap, false);
    }
    if (compression == BmpCompression::run_length_4) {
        return layout.decode_run_length(bitmap, true);
    }
    if (layout.raw_height == 0) {
        return BmpResult::success;
    }
    auto const rows = static_cast<std::uint32_t>(layout.height) > 1 ? static_cast<std::uint32_t>(layout.height) : 1;
    auto* row = bitmap->pixels.get();
    auto position = layout.pixel_start;
    for (std::uint32_t index = 0; index != rows; ++index) {
        layout.decode_row(position, row);
        row = row + static_cast<std::uint32_t>(layout.width);
    }
    return layout.finish(bitmap);
}
}

std::int32_t BMPBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    return static_cast<std::int32_t>(decode_bmp(data, size, bitmap));
}

namespace {

constexpr std::int32_t TGA_HEADER_ZERO_BYTES = 9;
constexpr std::int32_t TGA_MAXIMUM_PACKET = 0x80;
constexpr std::uint8_t TGA_RUN_HEADER = 0x7f;

void write_tga_header(File& file, std::int32_t width, std::int32_t height, TgaImageType image_type, bool has_alpha) {
    file.write_byte(0);
    file.write_byte(0);
    file.write_byte(static_cast<std::uint8_t>(image_type));
    for (std::int32_t index = 0; index != TGA_HEADER_ZERO_BYTES; ++index) {
        file.write_byte(0);
    }
    file.write_uint16(static_cast<std::uint16_t>(width));
    file.write_uint16(static_cast<std::uint16_t>(height));
    file.write_byte(static_cast<std::uint8_t>(has_alpha ? 32 : 24));
    file.write_byte(has_alpha ? 8 : 0);
}

std::array<std::uint8_t, 4> tga_pixel_bytes(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value),
            static_cast<std::uint8_t>(value >> 24)};
}

enum class TgaRunState {
    start,
    first,
    run,
    raw,
};
}

void TargaBitmapLoaderAndSaver::write_uncompressed(File* file, std::int32_t width, std::int32_t height, std::uint32_t const* pixels, bool has_alpha) {
    write_tga_header(*file, width, height, TgaImageType::true_color, has_alpha);
    if (height < 1 || width < 1) {
        return;
    }
    std::array<std::uint8_t, 0x400> buffer;
    std::int32_t filled = 0;
    auto const flush_size = has_alpha ? 0x3e4 : 0x3e7;
    for (std::int32_t row = 0; row != height; ++row) {
        for (std::int32_t column = 0; column != width; ++column) {
            auto const bytes = tga_pixel_bytes(*pixels++);
            buffer[static_cast<std::size_t>(filled)] = bytes[0];
            buffer[static_cast<std::size_t>(filled) + 1] = bytes[1];
            buffer[static_cast<std::size_t>(filled) + 2] = bytes[2];
            if (has_alpha) {
                buffer[static_cast<std::size_t>(filled) + 3] = bytes[3];
                filled += 4;
            } else {
                filled += 3;
            }
            if (filled == flush_size) {
                file->write(buffer.data(), 1, static_cast<std::size_t>(flush_size));
                filled = 0;
            }
        }
    }
    if (filled >= 1) {
        file->write(buffer.data(), 1, static_cast<std::size_t>(filled));
    }
}

void TargaBitmapLoaderAndSaver::write_run_length(File* file, std::int32_t width, std::int32_t height, std::uint32_t const* pixels, bool has_alpha) {
    auto const total = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    write_tga_header(*file, width, height, TgaImageType::run_length_true_color, has_alpha);
    if (total < 1) {
        return;
    }
    std::size_t const pixel_bytes = has_alpha ? 4 : 3;
    auto const write_pixel = [&](std::uint32_t value) {
        auto const bytes = tga_pixel_bytes(value);
        file->write(bytes.data(), pixel_bytes, 1);
    };
    auto const opaque = [&](std::uint32_t value) {
        if (has_alpha) {
            return value;
        }
        PackedColor color{value};
        color.set_alpha(0xff);
        return color.channels;
    };
    auto state = TgaRunState::start;
    std::int32_t count = 0;
    std::uint32_t const* raw_start = nullptr;
    std::uint32_t previous = 0;
    auto const* read = pixels;
    for (std::int32_t index = 0; index != total; ++index) {
        auto const* next = read;
        switch (state) {
        case TgaRunState::start:
            previous = opaque(*next++);
            state = TgaRunState::first;
            count = 1;
            raw_start = read;
            break;
        case TgaRunState::first: {
            auto const value = opaque(*read++);
            next = read;
            ++count;
            if (previous != value) {
                previous = value;
                state = TgaRunState::raw;
            } else {
                state = TgaRunState::run;
            }
            break;
        }
        case TgaRunState::run: {
            auto const value = opaque(*next++);
            auto const grown = count + 1;
            if (value != previous || grown == TGA_MAXIMUM_PACKET) {
                if (grown == TGA_MAXIMUM_PACKET) {
                    file->write_byte(static_cast<std::uint8_t>(count ^ TGA_MAXIMUM_PACKET));
                    write_pixel(previous);
                    state = TgaRunState::start;
                    count = 0;
                } else {
                    file->write_byte(static_cast<std::uint8_t>(count + TGA_RUN_HEADER));
                    write_pixel(previous);
                    state = TgaRunState::first;
                    previous = value;
                    count = 1;
                    raw_start = read;
                }
            } else {
                count = grown;
            }
            break;
        }
        case TgaRunState::raw: {
            auto const value = *read++;
            next = read;
            auto const grown = count + 1;
            if (value == previous || grown == TGA_MAXIMUM_PACKET) {
                if (grown != TGA_MAXIMUM_PACKET) {
                    file->write_byte(static_cast<std::uint8_t>(count - 2));
                    if (count >= 2) {
                        for (auto remaining = count - 1; remaining != 0; --remaining) {
                            write_pixel(*raw_start++);
                        }
                    }
                    state = TgaRunState::run;
                    count = 2;
                } else {
                    file->write_byte(static_cast<std::uint8_t>(count));
                    for (std::int32_t offset = 0; offset != TGA_MAXIMUM_PACKET; ++offset) {
                        write_pixel(raw_start[offset]);
                    }
                    state = TgaRunState::start;
                    count = 0;
                    raw_start += TGA_MAXIMUM_PACKET;
                }
            } else {
                previous = value;
                count = grown;
            }
            break;
        }
        }
        read = next;
    }
    if (state == TgaRunState::raw || state == TgaRunState::first) {
        file->write_byte(static_cast<std::uint8_t>(count - 1));
        for (auto remaining = count; remaining >= 1; --remaining) {
            write_pixel(*raw_start++);
        }
        return;
    }
    if (state == TgaRunState::run) {
        file->write_byte(static_cast<std::uint8_t>(count + TGA_RUN_HEADER));
        write_pixel(previous);
    }
}

std::int32_t TargaBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    PaletteScope scope;
    bitmap->clear();
    return static_cast<std::int32_t>(decode_tga(data, size, bitmap, scope.palette));
}

namespace {
GifResult decode_gif(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) {
    bitmap->clear();
    GIFDecoder decoder = {.bitmap = bitmap};
    decoder.global_palette.fill(0xff000000);
    decoder.local_palette.fill(0xff000000);
    decoder.global_palette[1] = 0xffffffff;
    if (size < GIF_SIGNATURE_SIZE) {
        return GifResult::truncated;
    }
    if (data[0] != 'G' || data[1] != 'I' || data[2] != 'F') {
        return GifResult::not_a_gif;
    }
    if (!is_digit(data[3]) || !is_digit(data[4]) || !(data[5] >= 'a' && data[5] <= 'z')) {
        return GifResult::not_a_gif;
    }
    if (size - GIF_SIGNATURE_SIZE < GIF_SCREEN_DESCRIPTOR_END - GIF_SIGNATURE_SIZE) {
        return GifResult::truncated;
    }
    decoder.screen_width = read_value<std::uint16_t>(data + 6);
    decoder.screen_height = read_value<std::uint16_t>(data + 8);
    BitmapSize const dimensions = {.width = static_cast<std::int32_t>(decoder.screen_width), .height = static_cast<std::int32_t>(decoder.screen_height)};
    if (!dimensions.is_valid(false)) {
        return GifResult::invalid_size;
    }
    auto const screen_flags = data[10];
    decoder.remaining = size - GIF_SCREEN_DESCRIPTOR_END;
    decoder.cursor = data + GIF_SCREEN_DESCRIPTOR_END;
    if ((screen_flags & 0x80) != 0) {
        auto const bits = (screen_flags & 7u) + 1;
        auto const table_size = std::size_t{3} << bits;
        if (decoder.remaining < table_size) {
            return GifResult::truncated;
        }
        decoder.remaining = decoder.remaining - table_size;
        for (std::uint32_t index = 0; (index >> bits) == 0; ++index) {
            decoder.global_palette[index] = gif_color(decoder.cursor + index * 3);
        }
        decoder.cursor = decoder.cursor + table_size;
    }
    bitmap->set_size(dimensions);
    if (bitmap->pixels == nullptr) {
        return GifResult::out_of_memory;
    }
    return decoder.decode_blocks();
}
}

std::int32_t GIFBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    return static_cast<std::int32_t>(decode_gif(data, size, bitmap));
}

namespace GIF {
void set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint32_t index, std::uint32_t const* palette, Transparency const* transparency) {
    if (x < 0 || y < 0) {
        return;
    }
    if (x >= bitmap->size.width || y >= bitmap->size.height) {
        return;
    }
    PackedColor color = {.channels = palette[index]};
    if (transparency->enabled && transparency->index == index) {
        color.set_alpha(0);
    }
    auto const row = static_cast<std::int64_t>(bitmap->size.height + ~y);
    bitmap->pixels[static_cast<std::int64_t>(bitmap->size.width) * row + static_cast<std::uint32_t>(x)] = color.channels;
}

std::uint32_t read_bits(std::uint32_t count, std::uint8_t const* data, std::size_t size, std::uint64_t* bit_position) {
    if (count < GIF_MINIMUM_READ_BITS || count > gif_maximum_code_bits) {
        throw GifResult::code_size_out_of_range;
    }
    auto const position = *bit_position;
    auto const byte_index = position >> 3;
    auto const shift = position & 7;
    auto const bits_needed = shift + count;
    auto const byte_count = (bits_needed + 7) / 8;
    if (byte_count + byte_index > size) {
        throw GifResult::invalid_code;
    }
    std::uint32_t value = 0;
    for (auto remaining = byte_count; remaining != 0; --remaining) {
        value = data[byte_index - 1 + remaining] | value << 8;
    }
    *bit_position = position + count;
    return (value >> shift) & ~(0xffffffffu << count);
}

void append_code(std::int32_t code, DictionaryEntry const* dictionary, std::vector<std::uint8_t>* output) {
    auto const prefix = dictionary[code].prefix;
    if (prefix != GIF_NO_PREFIX) {
        append_code(prefix, dictionary, output);
    }
    output->push_back(dictionary[code].suffix);
}

GifResult decompress(std::uint8_t const* data, std::size_t size, std::uint32_t minimum_code_size, std::vector<std::uint8_t>* output) {
    if (minimum_code_size < GIF_MINIMUM_CODE_SIZE || minimum_code_size > GIF_MAXIMUM_CODE_SIZE) {
        return GifResult::code_size_out_of_range;
    }
    if (size > GIF_MAXIMUM_COMPRESSED_SIZE) {
        return GifResult::compressed_size_too_large;
    }
    std::uint64_t bit_position = 0;
    auto const clear_code = std::uint32_t{1} << minimum_code_size;
    auto const end_code = clear_code + 1;
    std::array<DictionaryEntry, GIF_LAST_CODE + 1> dictionary;
    auto bits_remaining = static_cast<std::uint64_t>(size) * 8;
    auto code_size = minimum_code_size + 1;
    auto next_code = clear_code + 2;
    auto known_codes = clear_code;
    auto after_clear = true;
    std::uint32_t previous = 0;
    try {
        while (bits_remaining >= code_size) {
            bits_remaining = bits_remaining - code_size;
            auto const code = read_bits(code_size, data, size, &bit_position);
            if (code == clear_code) {
                for (std::uint32_t index = 0; index != clear_code; ++index) {
                    dictionary[index].prefix = GIF_NO_PREFIX;
                    dictionary[index].suffix = static_cast<std::uint8_t>(index);
                }
                known_codes = clear_code;
                code_size = minimum_code_size + 1;
                next_code = clear_code + 2;
                after_clear = true;
            } else {
                if (code == end_code) {
                    return GifResult::success;
                }
                if (!after_clear && next_code <= GIF_LAST_CODE) {
                    auto root = 0;
                    if (code < known_codes) {
                        root = DictionaryEntry::root_code(dictionary.data(), static_cast<std::int32_t>(code));
                    } else {
                        if (code != next_code) {
                            return GifResult::invalid_code;
                        }
                        root = DictionaryEntry::root_code(dictionary.data(), static_cast<std::int32_t>(previous));
                    }
                    dictionary[next_code].suffix = dictionary[root].suffix;
                    dictionary[next_code].prefix = static_cast<std::int32_t>(previous);
                    auto const following = next_code + 1;
                    if (code_size < gif_maximum_code_bits && (following >> code_size) != 0) {
                        code_size = code_size + 1;
                    }
                    known_codes = following;
                    next_code = following;
                }
                append_code(static_cast<std::int32_t>(code), dictionary.data(), output);
                previous = code;
                after_clear = false;
            }
            if (bits_remaining == 0) {
                return GifResult::success;
            }
        }
        return GifResult::success;
    } catch (GifResult status) {
        return status;
    }
}
}
}
