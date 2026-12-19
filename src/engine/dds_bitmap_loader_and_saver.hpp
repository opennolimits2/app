#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct DDSBitmapLoaderAndSaver : BitmapLoaderAndSaver {
    char const* extension() const override;
    std::int32_t save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t level) override;
    std::int32_t load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const override;
};
}
