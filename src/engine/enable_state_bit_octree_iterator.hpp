#pragma once

#include "engine/game_object.hpp"
#include "engine/octree_iterator.hpp"

#include <cstdint>

namespace engine {
struct EnableStateBitOctreeIterator : OctreeIterator {
    EnableStateBitOctreeIterator(std::int32_t state_bit, bool only_state_bit_objects);

    std::int32_t state_bit = 0;
    bool only_state_bit_objects = false;

    bool accepts(GameObject* object) override;
    void apply(GameObject* object) override;
};
}
