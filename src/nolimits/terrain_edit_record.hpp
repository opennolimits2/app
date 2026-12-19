#pragma once

#include "nolimits/terrain_vertex.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {

struct TerrainVertexChange {
    TerrainVertex vertex{.layer_weights = 0xf, .height = 0x201f, .flags = 6};
    TerrainGridIndex index;
};

struct TerrainEditRecord {
    std::vector<TerrainVertexChange> previous;
    std::vector<TerrainVertexChange> changed;

    void add_previous(TerrainGridIndex const* index, TerrainVertex const* vertex);
    void add_changed(TerrainGridIndex const* index, TerrainVertex const* vertex);
    bool is_empty() const;
};

}
