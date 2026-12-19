#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/xml.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <cstddef>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
struct TerrainWaterSetup {
    std::string description;
    engine::IntrusivePointer<engine::Bitmap> preview;
    WaterTextureSettings water;

    TerrainWaterSetup();
    TerrainWaterSetup(TerrainWaterSetup const&) = delete;
    TerrainWaterSetup& operator=(TerrainWaterSetup const&) = delete;
    void reset();
    bool save(engine::JobState& job, engine::FilePath const& path) const;
    void write(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const;
    bool load(engine::JobState& job, engine::FilePath const& path);
    bool parse(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path);
};

struct TerrainWaterSetupScope {
    TerrainWaterSetup setup;
};
}
