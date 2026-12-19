#pragma once

#include "engine/octree_iterator.hpp"
#include "engine/game_object.hpp"

#include <cstddef>

namespace engine {
struct DynamicBitSet;
struct OrientedBoundingBox;

struct LightFindVisitor : OctreeIterator {
    LightFindVisitor(OrientedBoundingBox const* box, DynamicBitSet* result);

    OrientedBoundingBox const* box = nullptr;
    DynamicBitSet* result = nullptr;

    bool accepts(GameObject* object) override;
    void apply(GameObject* object) override;
};

}
