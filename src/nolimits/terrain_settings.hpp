#pragma once

#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct TerrainSettings {
    std::array<TerrainLayerValues, 8> layers;
    std::int32_t layer_count;
    WaterTextureSettings water;
    std::vector<TerrainVertex> vertices;
};

void assign_water_texture_settings(WaterTextureSettings& target, WaterTextureSettings const& source);
}
