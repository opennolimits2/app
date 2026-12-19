#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/node.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/vector_key_cache.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct NodeCache;

struct NodeRuntimeCacheNode : RefObject {
    NodeRuntimeCacheNode(Node* source_node, NodeRuntimeCacheNode* parent_node, NodeCache* cache);
    ~NodeRuntimeCacheNode() override;

    Matrix4x3rm<float> world;
    Matrix4x3rm<float> hierarchy;
    Matrix4x3rm<float> local;
    Matrix4x3rm<float> parent_hierarchy;
    double time = -1.0;
    Matrix3x3<float> fixed_rotation;
    Vector3<float> fixed_translation;
    Vector3<float> fixed_scale;
    IntrusivePointer<Node> node;
    IntrusivePointer<NodeRuntimeCacheNode> parent;
    IntrusivePointer<NodeRuntimeCacheNode> next;
    bool dirty = false;
    bool rotation_fixed = false;
    bool translation_fixed = false;
    bool scale_fixed = false;
    bool reset = false;

    bool update(double new_time);

private:
    template <typename Key>
    static std::int32_t key_index(std::vector<Key> const& keys, double at_time);
    static Vector3<float> interpolated_vector(std::vector<VectorKeyCache> const& cache, std::int32_t index, double at_time, bool hermite);
};
}
