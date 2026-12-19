#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct TargaBitmapLoaderAndSaver : BitmapLoaderAndSaver {
    std::int32_t save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t run_length) override;
    char const* extension() const override;
    std::int32_t load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const override;

private:
    static void write_uncompressed(File* file, std::int32_t width, std::int32_t height, std::uint32_t const* pixels, bool has_alpha);
    static void write_run_length(File* file, std::int32_t width, std::int32_t height, std::uint32_t const* pixels, bool has_alpha);
};
}
