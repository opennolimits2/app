#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct BackgroundGenerator;

struct BackgroundTextureLayer {
    engine::IntrusivePointer<engine::Bitmap> first_bitmap;
    engine::IntrusivePointer<engine::Bitmap> second_bitmap;
    engine::IntrusivePointer<engine::Bitmap> mask_bitmap;
    std::array<engine::Vector2<float>, 3> scales = {};
    TerrainLayerValues values;

    BackgroundTextureLayer() {}
};

void sample_background_layers(float x, float height, float z, float slope, void const*, void const*, std::size_t layer_count,
                              BackgroundTextureLayer const* layers, engine::Vector3<float>* color, float* alpha);
}
