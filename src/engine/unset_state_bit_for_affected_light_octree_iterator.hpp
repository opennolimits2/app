#pragma once

#include "engine/game_object.hpp"
#include "engine/octree_iterator.hpp"

#include <cstdint>

namespace engine {
struct UnsetStateBitForAffectedLightOctreeIterator : OctreeIterator {
    explicit UnsetStateBitForAffectedLightOctreeIterator(std::int32_t state_bit);

    std::int32_t state_bit = 0;

    bool accepts(GameObject* object) override;
    void apply(GameObject* object) override;
};
}
