#include "engine/light_map.hpp"

#include "engine/bitmap_loader_and_saver.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace engine {
LightMap::LightMap(File* file) : bitmap(create_bitmap()) {
    if (file != nullptr) {
        auto const loader_and_saver = create_png_bitmap_loader_and_saver(false);
        loader_and_saver->load_file(bitmap.get(), file);
    }
}

void LightMap::save(File* file) const {
    if (file == nullptr || bitmap.get() == nullptr) {
        return;
    }
    if (!file->open_for_writing()) {
        return;
    }
    auto const loader_and_saver = create_png_bitmap_loader_and_saver(false);
    loader_and_saver->save(file, bitmap.get(), BitmapSaveLayout::rgba, UINT8_MAX);
    file->close();
}
}
