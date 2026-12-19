#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"

#include <csetjmp>
#include <cstddef>
#include <cstdint>

namespace engine {
struct JPEGBitmapLoaderAndSaver : BitmapLoaderAndSaver {
    bool motion_jpeg_frame = false;

    std::int32_t save(File* file, Bitmap* bitmap, BitmapSaveLayout, std::uint8_t level) override;
    char const* extension() const override;
    std::int32_t load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const override;
};
}
