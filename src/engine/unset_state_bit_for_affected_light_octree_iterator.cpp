#include "engine/unset_state_bit_for_affected_light_octree_iterator.hpp"

#include "engine/game_object.hpp"
#include "engine/shadow_manager.hpp"

#include <cstdint>

namespace engine {
UnsetStateBitForAffectedLightOctreeIterator::UnsetStateBitForAffectedLightOctreeIterator(std::int32_t state_bit) : state_bit(state_bit) {}

void UnsetStateBitForAffectedLightOctreeIterator::apply(GameObject* object) {
    object->disable_engine_state_bit(static_cast<std::uint32_t>(state_bit));
}
}
