#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/terrain_layer_values.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct NoLimits2TerrainExtraLayerData : engine::ChunkedFileChunk {
    engine::FilePath detail_mask_texture;
    std::string description;
    std::uint32_t layer_index = 0;
    TerrainLayerDetailMode detail_mode = TerrainLayerDetailMode::multiply;
    float detail_fade_start = 0;
    float detail_fade_end = 0;
    float detail_mask_repeats = 0;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
