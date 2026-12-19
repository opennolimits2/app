#include "engine/png_bitmap_loader_and_saver.hpp"

#include "engine/file.hpp"
#include "engine/png.hpp"

#include <cstdint>

namespace engine::PNG {
std::int32_t PNGBitmapLoaderAndSaver::save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t level) {
    SaveState state;
    SaveOptions const options = {.run_length_only = false, .minimum_sum_heuristic = minimum_sum_heuristic};
    return static_cast<std::int32_t>(
        state.write_image(file, reinterpret_cast<std::uint8_t const*>(bitmap->pixels.get()), bitmap->size, bitmap->palette.get(), layout, level, &options));
}
}
