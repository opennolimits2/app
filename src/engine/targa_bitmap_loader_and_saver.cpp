#include "engine/targa_bitmap_loader_and_saver.hpp"

#include "engine/color.hpp"

#include <cstdint>

namespace engine {
char const* TargaBitmapLoaderAndSaver::extension() const {
    return ".tga";
}

std::int32_t TargaBitmapLoaderAndSaver::save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t run_length) {
    auto const has_alpha = layout != BitmapSaveLayout::rgb;
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (width < 1 || height < 1) {
        return -1;
    }
    if (!file->is_opened_for_writing()) {
        return -2;
    }
    auto const* pixels = bitmap->pixels.get();
    if (run_length != 0) {
        write_run_length(file, width, height, pixels, has_alpha);
    } else {
        write_uncompressed(file, width, height, pixels, has_alpha);
    }
    return 0;
}
}
