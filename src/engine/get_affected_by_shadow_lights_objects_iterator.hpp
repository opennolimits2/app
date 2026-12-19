#pragma once

#include "engine/game_object.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/vector.hpp"
#include "engine/visible_object.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct GetAffectedByShadowLightsObjectsIterator : OctreeIterator {
    GetAffectedByShadowLightsObjectsIterator(VisibleObjectList* receivers, ViewState const* view);

    VisibleObjectList* receivers = nullptr;
    ViewState const* view = nullptr;
    std::int32_t level_of_detail = 0;

    bool accepts(GameObject* object) override;
    void apply(GameObject* object) override;
};
}
