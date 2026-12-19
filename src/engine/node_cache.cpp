#include "engine/node_cache.hpp"

#include "engine/allege.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/standard_mesh.hpp"

#include <utility>

namespace engine {
NodeCache::~NodeCache() {
    auto current = std::move(first);
    while (current != nullptr) {
        current = std::move(current->next);
    }
}

IntrusivePointer<NodeRuntimeCacheNode> NodeCache::acquire(Node* source_node) {
    IntrusivePointer<NodeRuntimeCacheNode> result;
    ASSERT(source_node != nullptr);
    for (auto* cached = first.get(); cached != nullptr; cached = cached->next.get()) {
        if (cached->node.get() == source_node) {
            result = IntrusivePointer<NodeRuntimeCacheNode>::retained(cached);
            return result;
        }
    }
    auto* const parent_node = source_node->parent.get();
    if (parent_node != nullptr) {
        auto const parent_reference = acquire(parent_node);
        result.reset(new NodeRuntimeCacheNode(source_node, parent_reference.get(), this));
    }
    if (parent_node != nullptr) {
        ASSERT(first == nullptr);
    } else {
        result.reset(new NodeRuntimeCacheNode(source_node, nullptr, this));
    }
    first = result;
    return result;
}

void NodeCache::acquire_bone_node(MeshPart const& part, double time, IntrusivePointer<NodeRuntimeCacheNode>& reference) {
    ASSERT(part.bone_node != nullptr);
    reference = acquire(part.bone_node);
    reference->update(time);
}
}
