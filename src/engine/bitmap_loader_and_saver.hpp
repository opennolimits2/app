#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct File;
struct FilePath;
struct JobState;

enum class BitmapSaveLayout : std::int32_t {
    rgb = 0,
    rgba = 1,
    gray = 2,
    gray_alpha = 3,
    indexed = 4,
    indexed_transparent = 5,
};

struct BitmapLoaderAndSaver {
    virtual ~BitmapLoaderAndSaver() = default;
    virtual std::int32_t save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t level) = 0;
    virtual char const* extension() const = 0;
    virtual std::int32_t load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const = 0;

    std::int32_t load_file(Bitmap* bitmap, File* file) const;
    std::int32_t load_memory(Bitmap* bitmap, std::uint8_t const* data, std::size_t size) const;
    std::int32_t save_to_file(Bitmap* bitmap, FilePath const& path, bool append_extension, bool with_alpha, std::uint8_t quality);
};

using BitmapLoaderAndSaverReference = std::unique_ptr<BitmapLoaderAndSaver>;

BitmapLoaderAndSaverReference create_png_bitmap_loader_and_saver(bool minimum_sum_heuristic);

BitmapLoaderAndSaverReference create_jpeg_bitmap_loader_and_saver();

BitmapLoaderAndSaverReference create_dds_bitmap_loader_and_saver();

IntrusivePointer<Bitmap> decode_bitmap(JobState& job, File* file);
IntrusivePointer<Bitmap> load_bitmap(JobState& job, FilePath const& path);
}
