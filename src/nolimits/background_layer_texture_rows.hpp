#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/background_texture_layer.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct BackgroundGenerator;

struct BackgroundLayerTextureRows {
    BackgroundGenerator* generator = nullptr;
    engine::Bitmap* bitmap = nullptr;
    std::int32_t layer_count = 0;
    float cell_size = 0;
    std::int32_t size = 0;
    std::vector<BackgroundTextureLayer> const* environment_layers = nullptr;
    std::vector<BackgroundTextureLayer> const* terrain_layers = nullptr;
    double radius_squared = 0;

    void shade(std::int32_t const& first, std::int32_t const& last) const;
};
}
