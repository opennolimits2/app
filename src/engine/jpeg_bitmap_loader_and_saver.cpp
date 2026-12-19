#include "engine/jpeg_bitmap_loader_and_saver.hpp"

#include "engine/file.hpp"
#include "engine/jpeg_reader.hpp"
#include "engine/jpeg_writer.hpp"
#include "engine/log_function.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
enum class JpegResult : std::int32_t {
    success = 0,
    failure = -1,
    invalid_size = -2,
    save_failure = -3,
    write_failure = -4,
};

constexpr std::uint32_t LEVEL_MASK = 0xff;
}

char const* JPEGBitmapLoaderAndSaver::extension() const {
    return ".jpg";
}

std::int32_t JPEGBitmapLoaderAndSaver::save(File* file, Bitmap* bitmap, BitmapSaveLayout, std::uint8_t level) {
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (width == 0 || height == 0) {
        return static_cast<std::int32_t>(JpegResult::invalid_size);
    }
    JPEGWriter writer;
    if (setjmp(*writer.jump_buffer()) != 0) {
        log_warning("Fatal Error while saving JPEG: %s\n", writer.error_message());
        return static_cast<std::int32_t>(JpegResult::save_failure);
    }
    auto const quality = static_cast<std::int32_t>(((static_cast<std::uint32_t>(level) ^ LEVEL_MASK) * 0x323264u) >> 23u);
    writer.start(width, height, quality, motion_jpeg_frame, motion_jpeg_frame);
    if (height >= 1) {
        auto const stride = static_cast<std::uint32_t>(width) * 4;
        auto offset = static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(height - 1) * 4;
        for (std::int64_t remaining = height; remaining != 0; --remaining) {
            writer.write_scanline(reinterpret_cast<std::uint8_t const*>(bitmap->pixels.get()) + static_cast<std::int32_t>(offset));
            offset = offset - stride;
        }
    }
    std::uint8_t* data = nullptr;
    std::size_t size = 0;
    writer.finish();
    writer.output(&data, &size);
    return static_cast<std::int32_t>(file->write(data, size, 1) == 1 ? JpegResult::success : JpegResult::write_failure);
}

std::int32_t JPEGBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    JPEGReader reader;
    bitmap->clear();
    if (setjmp(*reader.jump_buffer()) != 0) {
        log_warning("Fatal Error while loading JPEG: %s\n", reader.error_message());
        return static_cast<std::int32_t>(JpegResult::failure);
    }
    bitmap->loaded_from_jpeg = true;
    reader.start(data, size);
    auto const dimensions = reader.read_header();
    if (!dimensions.is_valid(false)) {
        return static_cast<std::int32_t>(JpegResult::invalid_size);
    }
    bitmap->set_size(dimensions);
    auto* pixels = bitmap->pixels.get();
    auto row = dimensions.height - 1;
    while (reader.read_scanline() < dimensions.height) {
        reader.copy_scanline(reinterpret_cast<std::uint8_t*>(pixels + static_cast<std::int32_t>(static_cast<std::uint32_t>(dimensions.width) *
                                                                                                 static_cast<std::uint32_t>(row))));
        row = row - 1;
    }
    reader.finish();
    return static_cast<std::int32_t>(JpegResult::success);
}
}
