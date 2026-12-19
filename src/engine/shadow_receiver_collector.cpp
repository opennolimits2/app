#include "engine/shadow_receiver_collector.hpp"

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/get_affected_by_shadow_lights_objects_iterator.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/octree.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/view_state.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint8_t shadow_octree_flag = 0x2;
}

void ShadowReceiverCollector::collect(std::int32_t const& index) const {
    auto const* captured_view = view;
    auto* light = candidates[index].light;
    light->shadow_receivers_collected = true;
    if (!light->casts_shadows) {
        return;
    }
    light->shadow_receivers.clear();
    GetAffectedByShadowLightsObjectsIterator iterator(&light->shadow_receivers, captured_view);
    for (auto const* octree : octrees()) {
        if ((octree->flags & shadow_octree_flag) == 0) {
            continue;
        }
        octree->root->visit(&light->bounding_object, false, &iterator);
    }
}
}
