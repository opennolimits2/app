#include "engine/png_bitmap_loader_and_saver.hpp"
#include "engine/set_pixel_from_source_functor.hpp"
#include "engine/set_pixel_from_source_functor_gray8.hpp"
#include "engine/set_pixel_from_source_functor_rgb8.hpp"
#include "engine/set_pixel_from_source_functor_rgba8.hpp"
#include "engine/set_pixel_from_source_functor_universal.hpp"
#include "engine/png.hpp"
#include "engine/log_function.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/byte_order.hpp"
#include "engine/inflater.hpp"
#include "engine/runtime_exception.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <optional>

namespace engine::PNG {
namespace {
constexpr std::uint64_t SIGNATURE = 0x0a1a0a0d474e5089;
constexpr std::uint32_t HEADER_LENGTH = 13;
constexpr std::size_t SIGNATURE_LENGTH = 8;
constexpr std::size_t CHUNK_OVERHEAD = 12;



constexpr double SIZE_LIMIT = 4294967285.0;
constexpr std::uint64_t MAXIMUM_TOTAL_SIZE = 0xfffffff5;
constexpr std::uint32_t MAXIMUM_INTERLACED_EXTENT = 0x7ffffff7;

constexpr std::int32_t PALETTE_CAPACITY = 256;
constexpr std::uint32_t PALETTE_BYTES = 0x300;
constexpr std::uint32_t MAXIMUM_PALETTE_LENGTH = 0x302;

std::uint32_t read_big_endian(std::uint8_t const* bytes) {
    return Tools::load_big_endian<std::uint32_t>(bytes);
}

std::uint32_t read_word(std::uint8_t const* bytes) {
    std::uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}

std::uint32_t filtered_row_bytes(std::uint32_t columns, std::int32_t bits_per_pixel) {
    auto const bits = static_cast<std::int64_t>(static_cast<std::int32_t>(columns * static_cast<std::uint32_t>(bits_per_pixel)));
    auto const bytes = static_cast<std::uint32_t>((bits + 7) / 8);
    return bytes + 1;
}

std::uint32_t pass_raw_size(std::uint32_t columns, std::uint32_t rows, std::int32_t bits_per_pixel, double& product) {
    auto const row = filtered_row_bytes(columns, bits_per_pixel);
    product = static_cast<double>(static_cast<std::int32_t>(rows)) * static_cast<double>(row);
    return row * rows;
}

bool pass_columns_overflow(std::uint32_t columns, std::int32_t bits_per_pixel) {
    return static_cast<double>(bits_per_pixel) * static_cast<double>(static_cast<std::int32_t>(columns)) >= SIZE_LIMIT;
}

std::uint32_t accumulate_pass(std::uint32_t total, std::uint32_t columns, std::uint32_t rows, std::int32_t bits_per_pixel) {
    if (pass_columns_overflow(columns, bits_per_pixel)) {
        return UINT32_MAX;
    }
    double product = 0;
    auto const size = pass_raw_size(columns, rows, bits_per_pixel, product);
    if (product < SIZE_LIMIT && static_cast<std::uint64_t>(size) + total < MAXIMUM_TOTAL_SIZE) {
        return total + size;
    }
    return UINT32_MAX;
}

std::uint32_t interlaced_raw_size(std::uint32_t width, std::uint32_t height, std::int32_t bits_per_pixel) {
    if (width > MAXIMUM_INTERLACED_EXTENT || height > MAXIMUM_INTERLACED_EXTENT) {
        return 0;
    }
    std::uint32_t total = 0;
    if (width != 0 && height != 0) {
        total = accumulate_pass(total, (width + 7) >> 3, (height + 7) >> 3, bits_per_pixel);
    }
    if (width >= 5 && height != 0) {
        total = accumulate_pass(total, (width + 3) >> 3, (height + 7) >> 3, bits_per_pixel);
    }
    if (width != 0 && height >= 5) {
        total = accumulate_pass(total, (width + 3) >> 2, (height + 3) >> 3, bits_per_pixel);
    }
    if (width >= 3 && height != 0) {
        total = accumulate_pass(total, (width + 1) >> 2, (height + 3) >> 2, bits_per_pixel);
    }
    if (width != 0 && height >= 3) {
        total = accumulate_pass(total, (width + 1) >> 1, (height + 1) >> 2, bits_per_pixel);
    }
    if (width >= 2 && height != 0) {
        total = accumulate_pass(total, width >> 1, (height + 1) >> 1, bits_per_pixel);
    }
    if (width == 0 || height < 2) {
        return total;
    }
    return accumulate_pass(total, width, height >> 1, bits_per_pixel);
}

std::uint32_t grey_pixel(std::int32_t bit_depth, std::uint8_t const* source, std::int32_t index) {
    auto const unsigned_index = static_cast<std::uint32_t>(index);
    switch (bit_depth) {
    case 1: {
        auto const shift = 7u & ~unsigned_index;
        return ((source[index / 8] >> shift) & 1u) != 0 ? 0xffffffff : 0xff000000u;
    }
    case 2: {
        auto const shift = 6u & ~(unsigned_index << 1);
        return ((source[index / 4] >> shift) & 3u) * 0x555555u | 0xff000000u;
    }
    case 4: {
        auto const shift = 4u & ~(unsigned_index << 2);
        return ((source[index / 2] >> shift) & 0xfu) * 0x111111u | 0xff000000u;
    }
    case 8:
        return source[index] * 0x010101u | 0xff000000u;
    default:
        return source[static_cast<std::int64_t>(index) * 2] * 0x010101u | 0xff000000u;
    }
}

[[noreturn]] void throw_unsupported_depth(char const* format, std::int32_t bit_depth) {
    std::array<char, 128> message = {};
    std::snprintf(message.data(), message.size(), format, bit_depth);
    throw_runtime_exception(message.data());
}

std::uint32_t packed_palette_entry(std::int32_t bit_depth, std::uint8_t const* source, std::int32_t index) {
    auto const bit_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(bit_depth) * static_cast<std::uint32_t>(index));
    auto const* bytes = source + (static_cast<std::uint64_t>(static_cast<std::int64_t>(bit_offset)) >> 3);
    auto const end = (static_cast<std::uint32_t>(bit_offset) & 7u) + static_cast<std::uint32_t>(bit_depth);
    std::uint32_t value = 0;
    if (end < 9) {
        value = static_cast<std::uint32_t>(bytes[0]) >> (8 - end);
    } else {
        auto const shift = end - 8;
        auto const high = static_cast<std::uint32_t>(bytes[0]) << shift;
        auto const low = (static_cast<std::uint32_t>(bytes[1]) >> (16 - end)) & ~(~0u << shift);
        value = (low | high) & 0xffu;
    }
    return value & ~(~0u << static_cast<std::uint32_t>(bit_depth));
}

std::uint32_t* pixel_at(Bitmap* bitmap, std::int32_t x, std::int32_t y) {
    return bitmap->pixels.get() + (static_cast<std::int64_t>(y) * bitmap->size.width + x);
}

std::uint32_t rgb_pixel(std::uint8_t const* rgb) {
    return static_cast<std::uint32_t>(rgb[0]) | static_cast<std::uint32_t>(rgb[1]) << 8 | static_cast<std::uint32_t>(rgb[2]) << 16 | 0xff000000u;
}

struct Adam7Pass {
    std::uint32_t columns = 0;
    std::uint32_t rows = 0;
    std::uint64_t row_bytes = 0;
    std::uint32_t x_start = 0;
    std::uint32_t x_step = 0;
    std::uint32_t y_start = 0;
    std::uint32_t y_step = 0;
};

std::uint64_t unsigned_pass_row_bytes(std::uint32_t pixel_bits, std::uint32_t columns) {
    auto const bits = pixel_bits * columns;
    return (static_cast<std::uint64_t>(bits) + 7) / 8;
}

std::uint8_t const* write_pass(SetPixelFromSourceFunctor const& functor, Bitmap* bitmap, std::uint8_t const* row, Adam7Pass const& pass) {
    for (std::uint32_t pass_row = 0; pass_row < pass.rows; ++pass_row) {
        row = row + 1;
        auto const y = static_cast<std::int32_t>(pass.y_start + pass.y_step * pass_row);
        for (std::uint32_t column = 0; column < pass.columns; ++column) {
            auto const x = static_cast<std::int32_t>(pass.x_start + pass.x_step * column);
            functor.set_pixel(bitmap, x, y, row, static_cast<std::int32_t>(column));
        }
        row = row + pass.row_bytes;
    }
    return row;
}

PngLoadStatus write_interlaced(SetPixelFromSourceFunctor const& functor, Bitmap* bitmap, Header const& header, std::uint8_t const* data) {
    bitmap->set_size(BitmapSize{.width = header.width, .height = header.height});
    if (bitmap->pixels == nullptr) {
        return PngLoadStatus::out_of_memory;
    }
    auto const pixel_bits = static_cast<std::uint32_t>(functor.channels) * static_cast<std::uint32_t>(functor.bit_depth);
    auto const width = static_cast<std::uint32_t>(header.width);
    auto const height = static_cast<std::uint32_t>(header.height);
    auto const* row = data;
    if (width + 7 >= 8 && height + 7 >= 8) {
        auto const columns = (width + 7) >> 3;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns, .rows = (height + 7) >> 3, .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns), .x_step = 8, .y_step = 8});
    }
    if (width + 3 >= 8 && height + 7 >= 8) {
        auto const columns = (width + 3) >> 3;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns,
                          .rows = (height + 7) >> 3,
                          .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns),
                          .x_start = 4,
                          .x_step = 8,
                          .y_step = 8});
    }
    if (width + 3 >= 4 && height + 3 >= 8) {
        auto const columns = (width + 3) >> 2;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns,
                          .rows = (height + 3) >> 3,
                          .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns),
                          .x_step = 4,
                          .y_start = 4,
                          .y_step = 8});
    }
    if (width + 1 >= 4 && height + 3 >= 4) {
        auto const columns = (width + 1) >> 2;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns,
                          .rows = (height + 3) >> 2,
                          .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns),
                          .x_start = 2,
                          .x_step = 4,
                          .y_step = 4});
    }
    if (width + 1 >= 2 && height + 1 >= 4) {
        auto const columns = (width + 1) >> 1;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns,
                          .rows = (height + 1) >> 2,
                          .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns),
                          .x_step = 2,
                          .y_start = 2,
                          .y_step = 4});
    }
    if (width >= 2 && height + 1 >= 2) {
        auto const columns = width >> 1;
        row = write_pass(functor, bitmap, row,
                         {.columns = columns,
                          .rows = (height + 1) >> 1,
                          .row_bytes = unsigned_pass_row_bytes(pixel_bits, columns),
                          .x_start = 1,
                          .x_step = 2,
                          .y_step = 2});
    }
    if (width != 0 && height >= 2 && header.width >= 1) {
        auto const bits = static_cast<std::int64_t>(static_cast<std::int32_t>(pixel_bits * width));
        auto const row_bytes = static_cast<std::uint64_t>(bits + 7) / 8;
        write_pass(functor, bitmap, row,
                   {.columns = width, .rows = height >> 1, .row_bytes = row_bytes, .x_step = 1, .y_start = 1, .y_step = 2});
    }
    bitmap->flip_vertical();
    return PngLoadStatus::success;
}

PngLoadStatus write_progressive(SetPixelFromSourceFunctor const& functor, Bitmap* bitmap, Header const& header, std::uint8_t const* data) {
    bitmap->set_size(BitmapSize{.width = header.width, .height = header.height});
    if (bitmap->pixels == nullptr) {
        return PngLoadStatus::out_of_memory;
    }
    auto const width = header.width;
    if (width < 1) {
        return PngLoadStatus::success;
    }
    auto const height = header.height;
    auto const pixel_bits = static_cast<std::uint32_t>(functor.channels) * static_cast<std::uint32_t>(functor.bit_depth);
    auto const bits = static_cast<std::int64_t>(static_cast<std::int32_t>(pixel_bits * static_cast<std::uint32_t>(width)));
    if (height < 1) {
        return PngLoadStatus::success;
    }
    auto const stride = static_cast<std::uint64_t>(bits + 7) / 8 + 1;
    auto const* row = data + 1;
    auto remaining = static_cast<std::uint32_t>(height) + 1;
    do {
        functor.set_row(bitmap, width, static_cast<std::int32_t>(remaining - 2), row);
        row = row + stride;
        remaining = remaining - 1;
    } while (remaining > 1);
    return PngLoadStatus::success;
}

std::unique_ptr<SetPixelFromSourceFunctor> select_functor(Header const& header, std::uint8_t const* palette, std::int32_t palette_count,
                                                          Transparency const* transparency) {
    auto const depth = static_cast<std::int32_t>(header.bit_depth);
    auto universal = [&](std::int32_t channels, std::uint8_t is_palette) {
        return std::make_unique<SetPixelFromSourceFunctorUniversal>(channels, depth, is_palette, palette_count, palette, transparency);
    };
    switch (header.color_type) {
    case ColorType::grey:
        if (depth == 8) {
            return std::make_unique<SetPixelFromSourceFunctorGray8>(depth);
        }
        return universal(1, 0);
    case ColorType::rgb:
        if (depth == 16) {
            return universal(3, 0);
        }
        if (depth == 8) {
            return std::make_unique<SetPixelFromSourceFunctorRGB8>(depth);
        }
        return nullptr;
    case ColorType::palette:
        if (static_cast<std::uint32_t>(depth - 1) > 7) {
            return nullptr;
        }
        return universal(1, 1);
    case ColorType::grey_alpha:
        if (depth != 16 && depth != 8) {
            return nullptr;
        }
        return universal(2, 0);
    case ColorType::rgb_alpha:
        if (depth == 16) {
            return universal(4, 0);
        }
        if (depth == 8) {
            return std::make_unique<SetPixelFromSourceFunctorRGBA8>(depth);
        }
        return nullptr;
    default:
        return nullptr;
    }
}

bool is_grey_bit_depth(std::int32_t depth) {
    return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
}

bool supported_depth(Header const& header) {
    auto const depth = header.bit_depth;
    if (!is_grey_bit_depth(depth)) {
        return false;
    }
    switch (header.color_type) {
    case ColorType::grey:
        return true;
    case ColorType::rgb:
    case ColorType::grey_alpha:
    case ColorType::rgb_alpha:
        return depth == 8 || depth == 16;
    case ColorType::palette:
        return depth <= 8;
    default:
        return false;
    }
}

struct InflaterScope {
    Inflater inflater;
};

struct ChunkState {
    bool finished = false;
    std::int32_t palette_count = 0;
    std::uint32_t image_data_seen = 0;
    std::uint32_t image_data_closed = 0;
};

void read_palette(std::array<std::uint8_t, PALETTE_BYTES>& palette, ChunkState& state, std::uint8_t const* body, std::uint32_t length) {
    auto const entries = length > MAXIMUM_PALETTE_LENGTH ? static_cast<std::uint32_t>(PALETTE_CAPACITY) : length / 3;
    if (state.palette_count != 0) {
        return;
    }
    auto const bytes = entries * 3;
    if (entries != 0) {
        std::memcpy(palette.data(), body, bytes > 1 ? bytes : 1);
    }
    if (entries <= 255) {
        std::memset(palette.data() + bytes, 0, static_cast<std::size_t>(PALETTE_BYTES - bytes));
    }
    state.palette_count = static_cast<std::int32_t>(entries);
}

void read_transparency(Transparency& transparency, ChunkState const& state, std::uint8_t const* body, std::uint32_t length) {
    transparency.present = true;
    auto const palette_count = static_cast<std::uint32_t>(state.palette_count);
    auto const available = length < palette_count ? length : palette_count;
    auto const copied = available < 256 ? available : 256u;
    if (copied != 0) {
        std::memcpy(transparency.alpha.data(), body, copied);
    }
    if (available > 255) {
        return;
    }
    std::memset(transparency.alpha.data() + copied, 0xff, 256 - copied);
}

PngLoadStatus read_chunks(Inflater& inflater, Header const& header, std::uint8_t const* data, std::size_t size, std::size_t header_chunk_size,
                          Crc32& crc, std::array<std::uint8_t, PALETTE_BYTES>& palette, Transparency& transparency, ChunkState& state) {
    if (header_chunk_size + SIGNATURE_LENGTH + CHUNK_OVERHEAD > size) {
        return PngLoadStatus::truncated;
    }
    auto offset = header_chunk_size + SIGNATURE_LENGTH;
    auto end = offset + CHUNK_OVERHEAD;
    while (true) {
        auto const* chunk = data + offset;
        auto const length = read_big_endian(chunk);
        if (end + length > size) {
            return PngLoadStatus::chunk_beyond_end;
        }
        crc.reset();
        if (crc.update(chunk + 4, static_cast<std::uint32_t>(length + 4)) != read_big_endian(data + offset + length + 8)) {
            return PngLoadStatus::checksum_mismatch;
        }
        auto const type = read_big_endian(chunk + 4);
        auto const* body = chunk + 8;
        if (type == IMAGE_DATA_CHUNK_TYPE) {
            if ((state.image_data_closed & 1) == 0 && length != 0) {
                auto const result = inflater.inflate(length, body);
                state.image_data_seen = (state.image_data_seen & 1) != 0 ? state.image_data_seen : 1;
                if (static_cast<std::uint32_t>(result) > 1) {
                    return PngLoadStatus::inflate_failed;
                }
            }
        } else if (type == IMAGE_END_CHUNK_TYPE) {
            state.image_data_closed = (state.image_data_seen & 1) | state.image_data_closed;
            state.finished = true;
            return PngLoadStatus::success;
        } else if (type == PALETTE_CHUNK_TYPE) {
            read_palette(palette, state, body, length);
        } else if (type == TRANSPARENCY_CHUNK_TYPE) {
            if (header.color_type == ColorType::palette) {
                read_transparency(transparency, state, body, length);
            }
        } else {
            state.image_data_closed = (state.image_data_seen & 1) | state.image_data_closed;
        }
        offset = offset + static_cast<std::uint32_t>(length + CHUNK_OVERHEAD);
        end = offset + CHUNK_OVERHEAD;
        if (end > size) {
            return PngLoadStatus::truncated;
        }
    }
}

PngLoadStatus decode(Inflater& inflater, AlignedBuffer& buffer, std::uint8_t const* data, std::size_t size, Bitmap* bitmap,
                     std::array<std::uint8_t, PALETTE_BYTES>& palette, Transparency& transparency) {
    if (size < SIGNATURE_LENGTH) {
        return PngLoadStatus::truncated;
    }
    std::uint64_t leading = 0;
    std::memcpy(&leading, data, sizeof(leading));
    if (leading != SIGNATURE) {
        return PngLoadStatus::not_png;
    }
    Crc32 crc;
    crc.initialize(0xedb88320u);
    Header header;
    std::size_t header_chunk_size = 0;
    auto const header_status = read_header_chunk(crc, header, data, SIGNATURE_LENGTH, size, header_chunk_size);
    if (header_status != PngLoadStatus::success) {
        return header_status;
    }
    auto const dimensions = BitmapSize{.width = header.width, .height = header.height};
    if (!dimensions.is_valid(false)) {
        return PngLoadStatus::invalid_size;
    }
    if (!supported_depth(header)) {
        return PngLoadStatus::unsupported_depth;
    }
    if (header.compression_method != DEFLATE_COMPRESSION_METHOD) {
        return PngLoadStatus::unsupported_compression;
    }
    if (header.filter_method != ADAPTIVE_FILTER_METHOD) {
        return PngLoadStatus::unsupported_filter;
    }
    if (header.interlace_method > INTERLACE_ADAM7) {
        return PngLoadStatus::unsupported_interlace;
    }
    auto const raw = raw_size(header);
    if (raw + 1 < 2) {
        return PngLoadStatus::invalid_raw_size;
    }
    buffer.data = static_cast<std::uint8_t*>(allocate_aligned_memory(raw));
    if (buffer.data == nullptr) {
        return PngLoadStatus::out_of_memory;
    }
    if (!inflater.initialize(raw, buffer.data)) {
        return PngLoadStatus::inflate_initialization;
    }
    ChunkState state;
    auto const chunk_status = read_chunks(inflater, header, data, size, header_chunk_size, crc, palette, transparency, state);
    inflater.end();
    if (!state.finished) {
        return chunk_status;
    }
    if ((state.image_data_seen & 1) == 0 || (state.image_data_closed & 1) == 0) {
        return PngLoadStatus::missing_image_data;
    }
    auto const unfilter_status = unfilter(header, buffer.data);
    if (unfilter_status != PngLoadStatus::success) {
        return unfilter_status;
    }
    return to_bitmap(bitmap, header, buffer.data, palette.data(), state.palette_count, &transparency);
}
}

std::uint32_t SetPixelFromSourceFunctorUniversal::palette_color(std::uint32_t entry) const {
    auto alpha = 0xff000000u;
    if (transparency->present) {
        alpha = static_cast<std::uint32_t>(transparency->alpha[entry]) << 24;
    }
    auto const* rgb = palette + static_cast<std::uint64_t>(entry) * 3;
    return alpha | static_cast<std::uint32_t>(rgb[2]) << 16 | static_cast<std::uint32_t>(rgb[1]) << 8 | rgb[0];
}

SetPixelFromSourceFunctor::SetPixelFromSourceFunctor(std::int32_t channels, std::int32_t bit_depth)
    : channels(channels), bit_depth(bit_depth) {}

void SetPixelFromSourceFunctor::set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const {
    if (width < 1) {
        return;
    }
    std::int32_t x = 0;
    do {
        set_pixel(bitmap, x, y, source, x);
        x = x + 1;
    } while (x != width);
}

void SetPixelFromSourceFunctorRGB8::set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const {
    *pixel_at(bitmap, x, y) = rgb_pixel(source + static_cast<std::int64_t>(index) * 3);
}

void SetPixelFromSourceFunctorRGB8::set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const {
    if (width < 1) {
        return;
    }
    auto* target = bitmap->pixels.get() + static_cast<std::int64_t>(y) * bitmap->size.width;
    for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(width); ++column) {
        target[column] = rgb_pixel(source + static_cast<std::uint64_t>(column) * 3);
    }
}

void SetPixelFromSourceFunctorRGBA8::set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const {
    *pixel_at(bitmap, x, y) = read_word(source + static_cast<std::int64_t>(index) * 4);
}

void SetPixelFromSourceFunctorRGBA8::set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const {
    if (width < 1) {
        return;
    }
    auto* target = bitmap->pixels.get() + static_cast<std::int64_t>(y) * bitmap->size.width;
    for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(width); ++column) {
        target[column] = read_word(source + static_cast<std::uint64_t>(column) * 4);
    }
}

SetPixelFromSourceFunctorRGB8::SetPixelFromSourceFunctorRGB8(std::int32_t bit_depth) : SetPixelFromSourceFunctor(3, bit_depth) {}

SetPixelFromSourceFunctorRGBA8::SetPixelFromSourceFunctorRGBA8(std::int32_t bit_depth) : SetPixelFromSourceFunctor(4, bit_depth) {}

SetPixelFromSourceFunctorGray8::SetPixelFromSourceFunctorGray8(std::int32_t bit_depth) : SetPixelFromSourceFunctor(1, bit_depth) {}

SetPixelFromSourceFunctorUniversal::SetPixelFromSourceFunctorUniversal(std::int32_t channels, std::int32_t bit_depth,
                                                                       std::uint8_t is_palette, std::int32_t palette_count,
                                                                       std::uint8_t const* palette, Transparency const* transparency)
    : SetPixelFromSourceFunctor(channels, bit_depth),
      is_palette(is_palette),
      palette_count(palette_count),
      palette(palette),
      transparency(transparency) {}

void SetPixelFromSourceFunctorGray8::set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const {
    *pixel_at(bitmap, x, y) = source[index] * 0x010101u | 0xff000000u;
}

void SetPixelFromSourceFunctorGray8::set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const {
    if (width < 1) {
        return;
    }
    auto* target = bitmap->pixels.get() + static_cast<std::int64_t>(y) * bitmap->size.width;
    for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(width); ++column) {
        target[column] = source[column] * 0x010101u | 0xff000000u;
    }
}

void SetPixelFromSourceFunctorUniversal::set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source,
                                                   std::int32_t index) const {
    if (static_cast<std::uint32_t>(channels - 1) > 3) {
        return;
    }
    auto const depth = bit_depth;
    switch (channels) {
    case 1:
        if (is_palette == 0) {
            if (static_cast<std::uint32_t>(depth - 1) > 15 || ((1u << (depth - 1)) & 0x808b) == 0) {
                throw_unsupported_depth("PNGLoader: setPixel: NotImplementedBitDepth: %d", depth);
            }
            *pixel_at(bitmap, x, y) = grey_pixel(depth, source, index);
            return;
        }
        if (depth == 8) {
            auto const entry = static_cast<std::uint32_t>(source[index]);
            if (palette_count <= static_cast<std::int32_t>(entry)) {
                return;
            }
            *pixel_at(bitmap, x, y) = palette_color(entry);
            return;
        }
        if (static_cast<std::uint32_t>(depth - 1) > 6) {
            return;
        }
        {
            auto const entry = packed_palette_entry(depth, source, index);
            if (palette_count <= static_cast<std::int32_t>(entry)) {
                return;
            }
            *pixel_at(bitmap, x, y) = palette_color(entry);
        }
        return;
    case 2: {
        std::uint8_t const* pixel = nullptr;
        if (depth == 16) {
            pixel = source + static_cast<std::int64_t>(index) * 4;
        } else if (depth == 8) {
            pixel = source + static_cast<std::int64_t>(index) * 2;
        } else {
            return;
        }
        auto const grey = static_cast<std::uint32_t>(pixel[0]);
        auto const alpha = static_cast<std::uint32_t>(depth == 16 ? pixel[2] : pixel[1]);
        *pixel_at(bitmap, x, y) = grey << 8 | grey << 16 | alpha << 24 | grey;
        return;
    }
    case 3:
        if (depth == 16) {
            auto const* pixel = source + static_cast<std::int64_t>(index) * 6;
            *pixel_at(bitmap, x, y) = static_cast<std::uint32_t>(pixel[0]) | static_cast<std::uint32_t>(pixel[2]) << 8 |
                                      static_cast<std::uint32_t>(pixel[4]) << 16 | 0xff000000u;
            return;
        }
        if (depth == 8) {
            *pixel_at(bitmap, x, y) = rgb_pixel(source + static_cast<std::int64_t>(index) * 3);
        }
        return;
    default:
        if (depth == 16) {
            auto const* pixel = source + static_cast<std::int64_t>(index) * 8;
            *pixel_at(bitmap, x, y) = static_cast<std::uint32_t>(pixel[0]) | static_cast<std::uint32_t>(pixel[2]) << 8 |
                                      static_cast<std::uint32_t>(pixel[4]) << 16 | static_cast<std::uint32_t>(pixel[6]) << 24;
            return;
        }
        if (depth == 8) {
            *pixel_at(bitmap, x, y) = read_word(source + static_cast<std::int64_t>(index) * 4);
        }
        return;
    }
}

PNGBitmapLoaderAndSaver::PNGBitmapLoaderAndSaver(bool use_minimum_sum_heuristic) : minimum_sum_heuristic(use_minimum_sum_heuristic) {}

char const* PNGBitmapLoaderAndSaver::extension() const {
    return ".png";
}

std::int32_t PNGBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    InflaterScope scope;
    Transparency transparency;
    std::array<std::uint8_t, PALETTE_BYTES> palette = {};
    bitmap->clear();
    AlignedBuffer buffer;
    return static_cast<std::int32_t>(decode(scope.inflater, buffer, data, size, bitmap, palette, transparency));
}

std::int32_t bits_per_pixel(Header const& header) {
    auto const depth = static_cast<std::int32_t>(header.bit_depth);
    switch (header.color_type) {
    case ColorType::grey:
        if (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16) {
            return depth;
        }
        return 0;
    case ColorType::rgb:
        if (depth == 8) {
            return 24;
        }
        return depth == 16 ? 48 : 0;
    case ColorType::palette:
        return static_cast<std::uint32_t>(depth - 1) < 8 ? depth : 0;
    case ColorType::grey_alpha:
        if (depth == 8) {
            return 16;
        }
        return depth == 16 ? 32 : 0;
    case ColorType::rgb_alpha:
        if (depth == 8) {
            return 32;
        }
        return depth == 16 ? 64 : 0;
    default:
        return 0;
    }
}

std::uint32_t raw_size(Header const& header, std::int32_t bits_per_pixel) {
    if (header.interlace_method == INTERLACE_ADAM7) {
        return interlaced_raw_size(static_cast<std::uint32_t>(header.width), static_cast<std::uint32_t>(header.height), bits_per_pixel);
    }
    if (header.interlace_method != INTERLACE_NONE) {
        return 0;
    }
    auto const width = header.width;
    auto const height = header.height;
    if (width < 1 || height < 1) {
        return 0;
    }
    if (static_cast<double>(bits_per_pixel) * static_cast<double>(width) >= SIZE_LIMIT) {
        return UINT32_MAX;
    }
    double product = 0;
    auto const size = pass_raw_size(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), bits_per_pixel, product);
    if (product < SIZE_LIMIT && size < MAXIMUM_TOTAL_SIZE) {
        return size;
    }
    return UINT32_MAX;
}

PngLoadStatus read_header_chunk(Crc32& crc, Header& header, std::uint8_t const* data, std::size_t offset, std::size_t size, std::size_t& chunk_size) {
    if (offset + CHUNK_OVERHEAD > size) {
        return PngLoadStatus::truncated;
    }
    auto const* chunk = data + offset;
    auto const length = read_big_endian(chunk);
    if (offset + CHUNK_OVERHEAD + length > size) {
        return PngLoadStatus::chunk_beyond_end;
    }
    auto const* type = chunk + 4;
    chunk_size = static_cast<std::uint32_t>(length + CHUNK_OVERHEAD);
    auto const checksum = read_big_endian(data + offset + length + 8);
    crc.reset();
    if (crc.update(type, static_cast<std::uint32_t>(length + 4)) != checksum) {
        return PngLoadStatus::checksum_mismatch;
    }
    if (read_big_endian(type) != HEADER_CHUNK_TYPE || length < HEADER_LENGTH) {
        return PngLoadStatus::not_png;
    }
    header.width = static_cast<std::int32_t>(read_big_endian(chunk + 8));
    header.height = static_cast<std::int32_t>(read_big_endian(chunk + 12));
    header.bit_depth = chunk[16];
    header.color_type = static_cast<ColorType>(chunk[17]);
    header.compression_method = chunk[18];
    header.filter_method = chunk[19];
    header.interlace_method = chunk[20];
    return PngLoadStatus::success;
}

std::uint32_t raw_size(Header const& header) {
    auto const supported = header.filter_method == ADAPTIVE_FILTER_METHOD && header.color_type <= ColorType::rgb_alpha;
    auto const pixel_bits = supported ? bits_per_pixel(header) : 0;
    if (pixel_bits == 0) {
        log_warning("Unsupported PNG Format! Filter: %d, Bitdepth: %d, Colortype: %d\n", header.filter_method, header.bit_depth, static_cast<std::int32_t>(header.color_type));
        return 0;
    }
    return raw_size(header, pixel_bits);
}

void unfilter_rows_of_pixel_size(std::int32_t bytes_per_pixel, std::int32_t stride, std::int32_t height, std::int32_t pixels, std::uint8_t* data) {
    if (height < 1) {
        return;
    }
    auto const row_bytes = static_cast<std::int64_t>(pixels) * bytes_per_pixel;
    auto const offset = static_cast<std::int64_t>(bytes_per_pixel);
    auto* line = data;
    for (std::int32_t row = 0; row < height; ++row) {
        auto const filter = static_cast<FilterType>(line[0]);
        auto* current = line + 1;
        auto const* previous = current - stride;
        switch (filter) {
        case FilterType::sub:
            for (auto index = offset; index < row_bytes; ++index) {
                current[index] = static_cast<std::uint8_t>(current[index] + current[index - offset]);
            }
            break;
        case FilterType::up:
            if (row != 0) {
                for (std::int64_t index = 0; index < row_bytes; ++index) {
                    current[index] = static_cast<std::uint8_t>(current[index] + previous[index]);
                }
            }
            break;
        case FilterType::average:
            for (std::int64_t index = 0; index < row_bytes; ++index) {
                std::uint32_t const left = index >= offset ? current[index - offset] : 0;
                std::uint32_t const up = row != 0 ? previous[index] : 0;
                current[index] = static_cast<std::uint8_t>(current[index] + ((left + up) >> 1));
            }
            break;
        case FilterType::paeth:
            for (std::int64_t index = 0; index < row_bytes; ++index) {
                std::int32_t const left = index >= offset ? current[index - offset] : 0;
                std::int32_t const up = row != 0 ? previous[index] : 0;
                std::int32_t const diagonal = row != 0 && index >= offset ? previous[index - offset] : 0;
                auto const estimate = left + up - diagonal;
                auto const left_distance = estimate > left ? estimate - left : left - estimate;
                auto const up_distance = estimate > up ? estimate - up : up - estimate;
                auto const diagonal_distance = estimate > diagonal ? estimate - diagonal : diagonal - estimate;
                auto predictor = left;
                if (left_distance > diagonal_distance || left_distance > up_distance) {
                    predictor = up_distance > diagonal_distance ? diagonal : up;
                }
                current[index] = static_cast<std::uint8_t>(current[index] + predictor);
            }
            break;
        default:
            break;
        }
        line = line + stride;
    }
}

template <std::int32_t bytes_per_pixel>
void unfilter_rows(std::int32_t stride, std::int32_t height, std::int32_t pixels, std::uint8_t* data) {
    unfilter_rows_of_pixel_size(bytes_per_pixel, stride, height, pixels, data);
}

template void unfilter_rows<1>(std::int32_t, std::int32_t, std::int32_t, std::uint8_t*);
template void unfilter_rows<2>(std::int32_t, std::int32_t, std::int32_t, std::uint8_t*);
template void unfilter_rows<3>(std::int32_t, std::int32_t, std::int32_t, std::uint8_t*);
template void unfilter_rows<4>(std::int32_t, std::int32_t, std::int32_t, std::uint8_t*);

std::uint8_t* unfilter_pass(std::uint8_t* data, std::int32_t width, std::int32_t height, std::int32_t bits_per_pixel) {
    auto const bytes_per_pixel = std::max(bits_per_pixel / 8, 1);
    auto const bits = static_cast<std::int64_t>(bits_per_pixel) * width;
    auto const row_bytes = static_cast<std::int32_t>((bits + 7) / 8);
    if (height < 1) {
        return data;
    }
    auto const pixels = row_bytes / bytes_per_pixel;
    if (pixels < 1) {
        return data;
    }
    auto const stride = static_cast<std::int32_t>(static_cast<std::uint32_t>(row_bytes) + 1);
    switch (bytes_per_pixel) {
    case 1:
        unfilter_rows<1>(stride, height, pixels, data);
        break;
    case 2:
        unfilter_rows<2>(stride, height, pixels, data);
        break;
    case 3:
        unfilter_rows<3>(stride, height, pixels, data);
        break;
    case 4:
        unfilter_rows<4>(stride, height, pixels, data);
        break;
    default:
        unfilter_rows_of_pixel_size(bytes_per_pixel, stride, height, pixels, data);
        break;
    }
    return data + static_cast<std::int32_t>(static_cast<std::uint32_t>(stride) * static_cast<std::uint32_t>(height));
}

PngLoadStatus unfilter(Header const& header, std::uint8_t* data) {
    if (header.filter_method != ADAPTIVE_FILTER_METHOD) {
        return PngLoadStatus::unsupported_format;
    }
    auto const depth = static_cast<std::int32_t>(header.bit_depth);
    std::int32_t pixel_bits = 0;
    switch (header.color_type) {
    case ColorType::grey:
        if (!is_grey_bit_depth(depth)) {
            throw_unsupported_depth("PNGLoader: unfilterData: NotImplementedBitDepth: %d", depth);
        }
        pixel_bits = depth;
        break;
    case ColorType::rgb:
        pixel_bits = depth == 8 || depth == 16 ? 3 * depth : 0;
        break;
    case ColorType::grey_alpha:
        pixel_bits = depth == 8 || depth == 16 ? 2 * depth : 0;
        break;
    case ColorType::rgb_alpha:
        pixel_bits = depth == 8 || depth == 16 ? 4 * depth : 0;
        break;
    case ColorType::palette:
        if (static_cast<std::uint32_t>(depth - 1) < 8) {
            pixel_bits = depth;
        }
        break;
    default:
        break;
    }
    if (pixel_bits == 0) {
        return PngLoadStatus::unsupported_format;
    }
    auto const width = static_cast<std::uint32_t>(header.width);
    auto const height = static_cast<std::uint32_t>(header.height);
    if (header.interlace_method == INTERLACE_ADAM7) {
        auto* pass = unfilter_pass(data, static_cast<std::int32_t>((width + 7) >> 3), static_cast<std::int32_t>((height + 7) >> 3), pixel_bits);
        pass = unfilter_pass(pass, static_cast<std::int32_t>((width + 3) >> 3), static_cast<std::int32_t>((height + 7) >> 3), pixel_bits);
        pass = unfilter_pass(pass, static_cast<std::int32_t>((width + 3) >> 2), static_cast<std::int32_t>((height + 3) >> 3), pixel_bits);
        pass = unfilter_pass(pass, static_cast<std::int32_t>((width + 1) >> 2), static_cast<std::int32_t>((height + 3) >> 2), pixel_bits);
        pass = unfilter_pass(pass, static_cast<std::int32_t>((width + 1) >> 1), static_cast<std::int32_t>((height + 1) >> 2), pixel_bits);
        pass = unfilter_pass(pass, static_cast<std::int32_t>(width >> 1), static_cast<std::int32_t>((height + 1) >> 1), pixel_bits);
        unfilter_pass(pass, header.width, static_cast<std::int32_t>(height >> 1), pixel_bits);
        return PngLoadStatus::success;
    }
    if (header.interlace_method != INTERLACE_NONE) {
        return PngLoadStatus::unsupported_format;
    }
    unfilter_pass(data, header.width, header.height, pixel_bits);
    return PngLoadStatus::success;
}

PngLoadStatus to_bitmap(Bitmap* bitmap, Header const& header, std::uint8_t const* data, std::uint8_t const* palette, std::int32_t palette_count,
                        Transparency const* transparency) {
    if (header.filter_method != ADAPTIVE_FILTER_METHOD || header.color_type > ColorType::rgb_alpha) {
        return PngLoadStatus::unsupported_format;
    }
    auto const selected = select_functor(header, palette, palette_count, transparency);
    if (!selected) {
        return PngLoadStatus::unsupported_format;
    }
    if (header.interlace_method == INTERLACE_ADAM7) {
        return write_interlaced(*selected, bitmap, header, data);
    }
    if (header.interlace_method != INTERLACE_NONE) {
        return PngLoadStatus::unsupported_format;
    }
    return write_progressive(*selected, bitmap, header, data);
}
}
