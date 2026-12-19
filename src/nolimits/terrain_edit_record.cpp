#include "nolimits/terrain_edit_record.hpp"

#include "nolimits/terrain.hpp"
#include "nolimits/terrain_commands.hpp"
#include "nolimits/terrain_vertex.hpp"

#include <array>
#include <vector>

namespace nolimits {
bool TerrainEditRecord::is_empty() const {
    return previous.empty();
}

void TerrainEditRecord::add_previous(TerrainGridIndex const* index, TerrainVertex const* source) {
    auto& added = previous.emplace_back();
    added.vertex = *source;
    added.index = *index;
}

void TerrainEditRecord::add_changed(TerrainGridIndex const* index, TerrainVertex const* source) {
    auto& added = changed.emplace_back();
    added.vertex = *source;
    added.index = *index;
}
}
