#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/texture.hpp"

#include <cstdint>

namespace nolimits {
struct SceneObjectInstanceBone {
    engine::IntrusivePointer<engine::RefObject> mesh_object;
    engine::IntrusivePointer<engine::Node> bone_node;
    engine::IntrusivePointer<engine::NodeRuntimeCacheNode> cache_node;
    std::int32_t part_index = -1;

    SceneObjectInstanceBone() = default;
    SceneObjectInstanceBone(engine::RefObject* owner, engine::Node* node, std::int32_t index);
};
}
