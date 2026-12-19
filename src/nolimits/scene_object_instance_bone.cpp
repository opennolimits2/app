#include "nolimits/scene_object_instance_bone.hpp"

#include "engine/moving_object.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object_instance_containers.hpp"

#include <cstdint>

namespace nolimits {
SceneObjectInstanceBone::SceneObjectInstanceBone(engine::RefObject* owner, engine::Node* node, std::int32_t index)
    : mesh_object(engine::IntrusivePointer<engine::RefObject>::retained(owner)),
      bone_node(engine::IntrusivePointer<engine::Node>::retained(node)),
      part_index(index) {
    cache_node = static_cast<engine::MovingObject*>(owner)->root_node_cache()->acquire(node);
}
}
