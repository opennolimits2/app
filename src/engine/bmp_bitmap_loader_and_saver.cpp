#include "engine/bmp_bitmap_loader_and_saver.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/image_formats.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {
namespace {
constexpr std::int32_t STATUS_INVALID_SIZE = -4;

constexpr std::int32_t status_not_writable = -10;

constexpr std::int32_t status_write_failed = -11;

constexpr std::uint16_t BITMAP_SIGNATURE = 0x4d42;

constexpr std::uint32_t PIXEL_DATA_OFFSET = 0x36;

constexpr std::uint32_t INFO_HEADER_SIZE = 0x28;

constexpr std::size_t FILE_HEADER_SIZE = 0xe;

constexpr std::uint32_t PIXELS_PER_METER = 0xb12;

constexpr std::size_t CHUNK_SIZE = 999;

constexpr std::uint32_t BYTES_PER_PIXEL = 3;

constexpr std::uint32_t ROW_ALIGNMENT_MASK = 3;

void store_word(std::uint8_t* destination, std::uint32_t value) {
    std::memcpy(destination, &value, sizeof(value));
}
}

std::int32_t BMPBitmapLoaderAndSaver::save(File* file, Bitmap* bitmap, BitmapSaveLayout, std::uint8_t) {
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (!(width >= 1 && height >= 1)) {
        return STATUS_INVALID_SIZE;
    }
    if (!file->is_opened_for_writing()) {
        return status_not_writable;
    }
    auto const row_bytes = static_cast<std::uint32_t>(width) * BYTES_PER_PIXEL;
    auto const padding = (0 - row_bytes) & ROW_ALIGNMENT_MASK;
    auto const* const pixels = bitmap->pixels.get();
    auto const image_size = (padding + row_bytes) * static_cast<std::uint32_t>(height);
    std::array<std::uint8_t, INFO_HEADER_SIZE> header;
    std::memcpy(header.data(), &BITMAP_SIGNATURE, sizeof(BITMAP_SIGNATURE));
    store_word(header.data() + 2, image_size + PIXEL_DATA_OFFSET);
    store_word(header.data() + 6, 0);
    store_word(header.data() + 10, PIXEL_DATA_OFFSET);
    auto written = file->write(header.data(), 1, FILE_HEADER_SIZE);
    auto succeeded = false;
    store_word(header.data(), INFO_HEADER_SIZE);
    store_word(header.data() + 4, static_cast<std::uint32_t>(width));
    store_word(header.data() + 8, static_cast<std::uint32_t>(height));
    store_word(header.data() + 12, 0x00180001);
    store_word(header.data() + 16, 0);
    store_word(header.data() + 20, image_size);
    store_word(header.data() + 24, PIXELS_PER_METER);
    store_word(header.data() + 28, PIXELS_PER_METER);
    store_word(header.data() + 32, 0);
    store_word(header.data() + 36, 0);
    if (written == FILE_HEADER_SIZE) {
        written = file->write(header.data(), 1, INFO_HEADER_SIZE);
        succeeded = written == INFO_HEADER_SIZE;
    }
    if (padding != 0) {
        std::memset(header.data(), 0, padding);
    }
    std::array<std::uint8_t, CHUNK_SIZE> chunk;
    std::int32_t row_offset = 0;
    for (std::int32_t row = 0; row != height; ++row) {
        std::size_t count = 0;
        auto row_succeeded = succeeded;
        auto const* pixel = pixels + static_cast<std::int64_t>(row_offset);
        for (std::int32_t remaining = width; remaining != 0; --remaining, ++pixel) {
            auto const previous = row_succeeded;
            PackedColor const color{.channels = *pixel};
            chunk[count] = color.blue();
            chunk[count + 1] = color.green();
            chunk[count + 2] = color.red();
            count += BYTES_PER_PIXEL;
            if (count != CHUNK_SIZE) {
                row_succeeded = previous;
                continue;
            }
            count = 0;
            row_succeeded = false;
            if (previous) {
                written = file->write(chunk.data(), 1, CHUNK_SIZE);
                row_succeeded = written == CHUNK_SIZE;
            }
        }
        succeeded = count == 0 && row_succeeded;
        if (count != 0 && row_succeeded) {
            written = file->write(chunk.data(), 1, count);
            succeeded = written == count;
        }
        if (padding != 0) {
            file->write(header.data(), 1, padding);
        }
        row_offset = row_offset + width;
    }
    return succeeded ? 0 : status_write_failed;
}

char const* BMPBitmapLoaderAndSaver::extension() const {
    return ".bmp";
}
}
