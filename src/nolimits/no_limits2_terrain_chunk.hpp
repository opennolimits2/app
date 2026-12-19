#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2TerrainChunk : ChunkedFileChunk {
    float extent_x = 0;
    float extent_z = 0;
    std::int32_t resolution_x = 0;
    std::int32_t resolution_z = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    WaterTextureSettings water;
    std::array<TerrainLayerChunkData, 8> layers{};
    std::int32_t layer_count = 0;
    std::vector<TerrainChunkCell> cells;
    std::vector<std::unique_ptr<ChunkedFileChunk>> extra_layer_data;
    std::vector<std::unique_ptr<ChunkedFileChunk>> user_layer_data;

    NoLimits2TerrainChunk();
};
}
