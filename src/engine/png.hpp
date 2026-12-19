#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/crc32.hpp"
#include "engine/deflater.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct File;

}

namespace engine::PNG {

enum class ColorType : std::uint8_t {
    grey = 0,
    rgb = 2,
    palette = 3,
    grey_alpha = 4,
    rgb_alpha = 6,
};

enum class FilterType : std::uint8_t {
    none = 0,
    sub = 1,
    up = 2,
    average = 3,
    paeth = 4,
};

enum class PngLoadStatus : std::int32_t {
    success = 0,
    not_png = 2,
    invalid_size = 3,
    truncated = -2,
    chunk_beyond_end = -4,
    checksum_mismatch = -5,
    unsupported_depth = -9,
    unsupported_compression = -10,
    unsupported_filter = -11,
    unsupported_interlace = -12,
    missing_image_data = -13,
    out_of_memory = -14,
    invalid_raw_size = -15,
    inflate_initialization = -16,
    inflate_failed = -17,
    unsupported_format = -18,
};

enum class PngSaveStatus : std::int32_t {
    success = 0,
    invalid_arguments = -1,
    not_writable = -2,
    write_failed = -4,
};

enum class PngFilterMode : std::int32_t {
    none = 0,
    sub = 1,
    adaptive = 2,
    adaptive_first_row = 3,
};

constexpr std::uint32_t HEADER_CHUNK_TYPE = 0x49484452;
constexpr std::uint32_t IMAGE_DATA_CHUNK_TYPE = 0x49444154;
constexpr std::uint32_t IMAGE_END_CHUNK_TYPE = 0x49454e44;
constexpr std::uint32_t PALETTE_CHUNK_TYPE = 0x504c5445;
constexpr std::uint32_t TRANSPARENCY_CHUNK_TYPE = 0x74524e53;
constexpr std::uint8_t DEFLATE_COMPRESSION_METHOD = 0;
constexpr std::uint8_t ADAPTIVE_FILTER_METHOD = 0;
constexpr std::uint8_t INTERLACE_NONE = 0;
constexpr std::uint8_t INTERLACE_ADAM7 = 1;

struct Header {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t bit_depth = 0;
    ColorType color_type = ColorType::grey;
    std::uint8_t compression_method = 0;
    std::uint8_t filter_method = 0;
    std::uint8_t interlace_method = 0;
};

struct Transparency {
    std::array<std::uint8_t, 256> alpha = {};
    std::array<std::byte, 8> unknown = {};
    bool present = false;
};

struct SaveOptions {
    bool run_length_only = false;
    bool minimum_sum_heuristic = false;
};

struct SaveState {
    std::vector<std::uint8_t> buffer;
    Deflater deflater;

    PngSaveStatus write_image(File* file, std::uint8_t const* pixels, BitmapSize size, BitmapPalette const* palette, BitmapSaveLayout layout, std::uint32_t level,
                             SaveOptions const* options);
};

std::int32_t bits_per_pixel(Header const& header);
std::uint32_t raw_size(Header const& header, std::int32_t bits_per_pixel);
PngLoadStatus read_header_chunk(Crc32& crc, Header& header, std::uint8_t const* data, std::size_t offset, std::size_t size, std::size_t& chunk_size);
std::uint32_t raw_size(Header const& header);

template <std::int32_t bytes_per_pixel>
void unfilter_rows(std::int32_t stride, std::int32_t height, std::int32_t pixels, std::uint8_t* data);

void unfilter_rows_of_pixel_size(std::int32_t bytes_per_pixel, std::int32_t stride, std::int32_t height, std::int32_t pixels, std::uint8_t* data);
std::uint8_t* unfilter_pass(std::uint8_t* data, std::int32_t width, std::int32_t height, std::int32_t bits_per_pixel);
PngLoadStatus unfilter(Header const& header, std::uint8_t* data);
PngLoadStatus to_bitmap(Bitmap* bitmap, Header const& header, std::uint8_t const* data, std::uint8_t const* palette, std::int32_t palette_count,
                        Transparency const* transparency);

FilterType choose_row_filter(SaveOptions const* options, std::int32_t row, std::uint32_t channel_mask, PngFilterMode mode, std::uint8_t const* pixels,
                               std::int32_t width, std::int32_t height);
void filter_row(SaveOptions const* options, std::uint8_t* output, std::uint32_t channel_mask, PngFilterMode mode, std::uint8_t const* pixels,
                std::int32_t width, std::int32_t height, std::int32_t row);
void write_idat_chunks(std::uint8_t const* data, std::size_t size, Crc32* crc, File* file);
void write_palette_chunk(File* file, BitmapPalette const* palette);
void write_transparency_chunk(File* file, BitmapPalette const* palette);
bool write_pixels(SaveOptions const* options, SaveState* state, std::uint8_t const* pixels, std::int32_t width, std::int32_t height,
                  std::uint32_t channel_mask, std::uint32_t level, File* file);

}
