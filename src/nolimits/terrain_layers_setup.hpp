#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/xml.hpp"
#include "nolimits/terrain_layer_values.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
struct TerrainLayersSetup {
    std::array<TerrainLayerValues, 8> layers;
    std::int32_t layer_count;
    std::string description;
    engine::IntrusivePointer<engine::Bitmap> preview;

    TerrainLayersSetup();
    TerrainLayersSetup(TerrainLayersSetup const&) = delete;
    TerrainLayersSetup& operator=(TerrainLayersSetup const&) = delete;
    void reset();
    bool save(engine::JobState& job, engine::FilePath const& path) const;
    void write(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const;
    bool load(engine::JobState& job, engine::FilePath const& path);
    bool parse(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path);

private:
    static void read_path(engine::XMLTagElement* layer_tag, char const* name, std::string& text, engine::FilePath const& directory,
                          engine::FilePath& destination);
    static void read_repeats_with_index(engine::XMLTagElement* layer_tag, char const* index_name, char const* value_name, std::int32_t& index,
                                        std::array<float, 4> const& repeats, double& value, float& destination);
    static bool read_value(engine::XMLTagElement* layer_tag, char const* name, double& value, float& destination);
};

struct TerrainLayersSetupScope {
    TerrainLayersSetup setup;
};
}
