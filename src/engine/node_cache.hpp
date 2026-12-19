#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/node.hpp"
#include "engine/node_runtime_cache_node.hpp"

namespace engine {

struct MeshPart;

struct NodeCache {
    IntrusivePointer<NodeRuntimeCacheNode> first;

    NodeCache() = default;
    NodeCache(NodeCache const&) = delete;
    NodeCache& operator=(NodeCache const&) = delete;
    ~NodeCache();
    IntrusivePointer<NodeRuntimeCacheNode> acquire(Node* node);
    void acquire_bone_node(MeshPart const& part, double time, IntrusivePointer<NodeRuntimeCacheNode>& reference);
};

}
