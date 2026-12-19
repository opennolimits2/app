#include "nolimits/terrain_view_job.hpp"

#include "engine/game_object.hpp"
#include "engine/octree.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/visible_object.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace nolimits {
TerrainViewJob::TerrainViewJob(Terrain& owning_terrain) : terrain(&owning_terrain) {}

TerrainViewJob::~TerrainViewJob() = default;

void TerrainViewJob::run() {
    plant_batches.clear();
    for (std::int32_t layer = 0; layer < terrain->layer_count; ++layer) {
        for (auto& slot : terrain->scatter_slots[static_cast<std::size_t>(layer)]) {
            if (auto* const octree = slot.octree.get(); octree != nullptr) {
                octree->root->collect_render_objects(&view, view.active_plane_mask, &plant_batches);
            }
        }
    }
}
}
