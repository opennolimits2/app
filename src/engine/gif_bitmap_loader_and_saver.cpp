#include "engine/gif_bitmap_loader_and_saver.hpp"

#include "engine/color.hpp"

#include <cstdint>

namespace engine {
std::int32_t GIFBitmapLoaderAndSaver::save(File*, Bitmap*, BitmapSaveLayout, std::uint8_t) {
    return 1;
}

char const* GIFBitmapLoaderAndSaver::extension() const {
    return ".gif";
}
}
