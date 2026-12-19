#include "engine/png.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/file.hpp"
#include "engine/runtime_exception.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::PNG {
namespace {
constexpr std::uint32_t CRC_POLYNOMIAL = 0xedb88320;
constexpr std::size_t MAXIMUM_CHUNK_SIZE = 0xfffffffe;
constexpr std::size_t OUTPUT_BUFFER_SIZE = 0x80000;
constexpr std::uint32_t MAXIMUM_PALETTE_SIZE = 0x100;
constexpr std::array<std::uint8_t, 8> SIGNATURE = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a};

struct ColorSetup {
    ColorType color_type = ColorType::grey;
    std::uint32_t channel_mask = 0;
    bool has_palette = false;
    bool has_transparency = false;
};

void update_chunk_type(Crc32& crc, std::uint32_t type) {
    std::array<std::uint8_t, 4> const bytes = {static_cast<std::uint8_t>(type >> 24), static_cast<std::uint8_t>(type >> 16),
                                                static_cast<std::uint8_t>(type >> 8), static_cast<std::uint8_t>(type)};
    crc.update(bytes.data(), bytes.size());
}

bool palette_is_usable(BitmapPalette const* palette) {
    if (palette == nullptr) {
        return false;
    }
    if (static_cast<std::uint32_t>(palette->size()) == 0) {
        return false;
    }
    return static_cast<std::uint32_t>(palette->size()) <= MAXIMUM_PALETTE_SIZE;
}
}

void write_idat_chunks(std::uint8_t const* data, std::size_t size, Crc32* crc, File* file) {
    while (size != 0) {
        auto const chunk = std::min(size, MAXIMUM_CHUNK_SIZE);
        crc->reset();
        file->write_uint32_big_endian(static_cast<std::uint32_t>(chunk));
        file->write_uint32_big_endian(IMAGE_DATA_CHUNK_TYPE);
        update_chunk_type(*crc, IMAGE_DATA_CHUNK_TYPE);
        file->write(data, chunk, 1);
        file->write_uint32_big_endian(crc->update(data, chunk));
        data += chunk;
        size -= chunk;
    }
}

void write_palette_chunk(File* file, BitmapPalette const* palette) {
    auto const count = static_cast<std::uint32_t>(palette->size());
    auto const byte_count = count * 3;
    std::vector<std::uint8_t> bytes(byte_count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const color = palette->color(index);
        bytes[index * 3] = static_cast<std::uint8_t>(color);
        bytes[index * 3 + 2] = static_cast<std::uint8_t>(color >> 16);
        bytes[index * 3 + 1] = static_cast<std::uint8_t>(color >> 8);
    }
    Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    file->write_uint32_big_endian(byte_count);
    file->write_uint32_big_endian(PALETTE_CHUNK_TYPE);
    update_chunk_type(crc, PALETTE_CHUNK_TYPE);
    file->write(bytes.data(), byte_count, 1);
    file->write_uint32_big_endian(crc.update(bytes.data(), byte_count));
}

void write_transparency_chunk(File* file, BitmapPalette const* palette) {
    auto const count = static_cast<std::uint32_t>(palette->size());
    std::vector<std::uint8_t> bytes(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        bytes[index] = static_cast<std::uint8_t>(palette->color(index) >> 24);
    }
    Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    file->write_uint32_big_endian(count);
    file->write_uint32_big_endian(TRANSPARENCY_CHUNK_TYPE);
    update_chunk_type(crc, TRANSPARENCY_CHUNK_TYPE);
    file->write(bytes.data(), count, 1);
    file->write_uint32_big_endian(crc.update(bytes.data(), count));
}

bool write_pixels(SaveOptions const* options, SaveState* state, std::uint8_t const* pixels, std::int32_t width, std::int32_t height,
                  std::uint32_t channel_mask, std::uint32_t level, File* file) {
    if (width == 0 || height == 0) {
        return false;
    }
    auto const channels = static_cast<std::uint32_t>(std::popcount(channel_mask & 0xf));
    Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    auto const row_stride = static_cast<std::int32_t>(channels * static_cast<std::uint32_t>(width));
    if (row_stride <= -2) {
        throw_runtime_exception("width too large");
    }
    auto const row_size = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(row_stride) + 1)));
    auto& buffer = state->buffer;
    if (buffer.size() < row_size) {
        buffer.resize(row_size);
    }
    auto* const filtered = buffer.data();
    auto const quality = static_cast<std::int32_t>((level * 0x4fu) >> 11u);
    auto strategy_base = DeflateStrategy::default_strategy;
    auto filter_mode = PngFilterMode::none;
    if (level != 0) {
        filter_mode = PngFilterMode::sub;
        if (level >= 0x1a && !options->run_length_only) {
            filter_mode = PngFilterMode::adaptive;
        }
        strategy_base = DeflateStrategy::filtered;
    }
    auto const strategy = options->run_length_only ? DeflateStrategy::run_length : strategy_base;
    auto* const deflater = &state->deflater;
    deflater->initialize(quality, strategy);
    filter_row(options, filtered, channel_mask, filter_mode, pixels, width, height, 0);
    deflater->set_input(static_cast<std::uint32_t>(row_size), filtered);
    AlignedBuffer output;
    output.data = static_cast<std::uint8_t*>(allocate_aligned_memory(OUTPUT_BUFFER_SIZE));
    deflater->set_output(static_cast<std::uint32_t>(OUTPUT_BUFFER_SIZE), output.data);
    std::uint64_t written = 0;
    std::int32_t next_row = 1;
    while (true) {
        auto const status = deflater->deflate(next_row == height);
        if (status != 0) {
            break;
        }
        auto const needs_input = deflater->needs_input();
        if (needs_input && next_row < height) {
            filter_row(options, filtered, channel_mask, filter_mode, pixels, width, height, next_row);
            deflater->set_input(static_cast<std::uint32_t>(row_size), filtered);
            ++next_row;
        }
        if (!deflater->output_full()) {
            continue;
        }
        auto const total = deflater->total_out();
        write_idat_chunks(output.data, total - written, &crc, file);
        deflater->set_output(static_cast<std::uint32_t>(OUTPUT_BUFFER_SIZE), output.data);
        written = total;
    }
    auto const total = deflater->total_out();
    if (total > written) {
        write_idat_chunks(output.data, total - written, &crc, file);
    }
    crc.reset();
    file->write_uint32_big_endian(0);
    file->write_uint32_big_endian(IMAGE_END_CHUNK_TYPE);
    update_chunk_type(crc, IMAGE_END_CHUNK_TYPE);
    file->write_uint32_big_endian(crc.update(nullptr, 0));
    return true;
}

PngSaveStatus SaveState::write_image(File* file, std::uint8_t const* pixels, BitmapSize size, BitmapPalette const* palette, BitmapSaveLayout layout,
                                     std::uint32_t level, SaveOptions const* options) {
    if (pixels == nullptr) {
        return PngSaveStatus::invalid_arguments;
    }
    if (size.width < 1) {
        return PngSaveStatus::invalid_arguments;
    }
    if (size.height < 1) {
        return PngSaveStatus::invalid_arguments;
    }
    if (static_cast<std::uint32_t>(layout) > static_cast<std::uint32_t>(BitmapSaveLayout::indexed_transparent)) {
        return PngSaveStatus::invalid_arguments;
    }
    ColorSetup setup = {.color_type = ColorType::rgb, .channel_mask = 7};
    switch (layout) {
    case BitmapSaveLayout::rgba:
        setup = {.color_type = ColorType::rgb_alpha, .channel_mask = 0xf};
        break;
    case BitmapSaveLayout::gray:
        setup = {.color_type = ColorType::grey, .channel_mask = 1};
        break;
    case BitmapSaveLayout::gray_alpha:
        setup = {.color_type = ColorType::grey_alpha, .channel_mask = 9};
        break;
    case BitmapSaveLayout::indexed:
        if (!palette_is_usable(palette)) {
            return PngSaveStatus::invalid_arguments;
        }
        setup = {.color_type = ColorType::palette, .channel_mask = 1, .has_palette = true, .has_transparency = false};
        break;
    case BitmapSaveLayout::indexed_transparent:
        if (!palette_is_usable(palette)) {
            return PngSaveStatus::invalid_arguments;
        }
        setup = {.color_type = ColorType::palette, .channel_mask = 1, .has_palette = true, .has_transparency = true};
        break;
    default:
        break;
    }
    if (!file->is_opened_for_writing()) {
        return PngSaveStatus::not_writable;
    }
    file->write(SIGNATURE.data(), SIGNATURE.size(), 1);
    Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    auto const width = static_cast<std::uint32_t>(size.width);
    auto const height = static_cast<std::uint32_t>(size.height);
    std::array<std::uint8_t, 13> header;
    header[0] = static_cast<std::uint8_t>(width >> 24);
    header[1] = static_cast<std::uint8_t>(width >> 16);
    header[2] = static_cast<std::uint8_t>(width >> 8);
    header[3] = static_cast<std::uint8_t>(width);
    header[4] = static_cast<std::uint8_t>(height >> 24);
    header[5] = static_cast<std::uint8_t>(height >> 16);
    header[6] = static_cast<std::uint8_t>(height >> 8);
    header[7] = static_cast<std::uint8_t>(height);
    header[8] = 8;
    header[9] = static_cast<std::uint8_t>(setup.color_type);
    header[10] = DEFLATE_COMPRESSION_METHOD;
    header[11] = ADAPTIVE_FILTER_METHOD;
    header[12] = INTERLACE_NONE;
    file->write_uint32_big_endian(static_cast<std::uint32_t>(header.size()));
    file->write_uint32_big_endian(HEADER_CHUNK_TYPE);
    update_chunk_type(crc, HEADER_CHUNK_TYPE);
    file->write(header.data(), header.size(), 1);
    file->write_uint32_big_endian(crc.update(header.data(), header.size()));
    if (setup.has_palette) {
        write_palette_chunk(file, palette);
    }
    if (setup.has_transparency) {
        write_transparency_chunk(file, palette);
    }
    SaveOptions const pixel_options = *options;
    auto const written = write_pixels(&pixel_options, this, pixels, size.width, size.height, setup.channel_mask, level, file);
    return written ? PngSaveStatus::success : PngSaveStatus::write_failed;
}
}
