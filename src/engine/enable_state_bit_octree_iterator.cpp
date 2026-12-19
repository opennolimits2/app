#include "engine/enable_state_bit_octree_iterator.hpp"

#include "engine/game_object.hpp"
#include "engine/shadow_manager.hpp"

#include <cstdint>

namespace engine {
EnableStateBitOctreeIterator::EnableStateBitOctreeIterator(std::int32_t state_bit, bool only_state_bit_objects)
    : state_bit(state_bit), only_state_bit_objects(only_state_bit_objects) {}

bool EnableStateBitOctreeIterator::accepts(GameObject* object) {
    return !only_state_bit_objects || has_flag(object->flags, GameObjectFlag::receives_light_state_bits);
}

void EnableStateBitOctreeIterator::apply(GameObject* object) {
    object->enable_engine_state_bit(static_cast<std::uint32_t>(state_bit));
}
}
