#pragma once

#include "engine/bitmap.hpp"
#include "engine/main_view.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/smaa_manager.hpp"

#include <memory>

namespace engine {
struct CoverageProgramSlot {
    std::unique_ptr<ReadColorPixelsCache> pixel_reader;
    Matrix4x3rm<float> camera = Matrix4x3rm<float>::identity();

    ~CoverageProgramSlot();
};
}
