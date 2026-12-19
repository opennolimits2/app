#include "engine/node_runtime_cache_node.hpp"

#include "engine/light.hpp"
#include "engine/node_cache.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector_key_cache.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
Vector3<float> NodeRuntimeCacheNode::interpolated_vector(std::vector<VectorKeyCache> const& cache, std::int32_t index, double at_time, bool hermite) {
    auto const& entry = cache[index];
    auto const& next = cache[index + 1];
    if (next.time <= at_time) {
        return next.value;
    }
    auto const fraction = static_cast<float>((at_time - entry.time) * entry.inverse_duration);
    if (!hermite) {
        auto const remaining = 1 - fraction;
        return {
            .x = entry.value.x * remaining + next.value.x * fraction,
            .y = entry.value.y * remaining + next.value.y * fraction,
            .z = entry.value.z * remaining + next.value.z * fraction,
        };
    }
    Vector3<float> value;
    Spline::interpolate_hermite_vector(fraction, entry.value, next.value, entry.tangent_at_from, entry.tangent_at_to, value);
    return value;
}

NodeRuntimeCacheNode::NodeRuntimeCacheNode(Node* source_node, NodeRuntimeCacheNode* parent_node, NodeCache* cache)
    : world(Matrix4x3rm<float>::identity()),
      hierarchy(Matrix4x3rm<float>::identity()),
      local(Matrix4x3rm<float>::identity()),
      parent_hierarchy(Matrix4x3rm<float>::identity()),
      node(IntrusivePointer<Node>::retained(source_node)),
      parent(IntrusivePointer<NodeRuntimeCacheNode>::retained(parent_node)),
      next(std::move(cache->first)) {}

NodeRuntimeCacheNode::~NodeRuntimeCacheNode() = default;
}
