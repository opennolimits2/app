#include "nolimits/terrain.hpp"

#include "engine/game_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shadow_manager.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>

namespace nolimits {
void TerrainScatterSlot::reset() {
    if (!cells.empty()) {
        if (octree != nullptr) {
            for (auto const& cell : cells) {
                auto* const instance = cell.instance.get();
                if (instance == nullptr) {
                    continue;
                }
                auto* const game_object = instance->game_object.get();
                if (game_object == nullptr) {
                    continue;
                }
                if (game_object->query_octree() != nullptr) {
                    octree->remove(game_object);
                }
            }
        }
        cells.clear();
    }
    if (octree != nullptr) {
        octree->unregister_from_engine();
        octree.reset();
    }
    scene_object.reset();
    ring_size = 0;
    origin_x = INT32_MIN;
    origin_z = INT32_MIN;
    rotation_spread = {};
}

TerrainScatterSlot::TerrainScatterSlot() = default;

TerrainScatterSlot::~TerrainScatterSlot() {
    reset();
}
}
