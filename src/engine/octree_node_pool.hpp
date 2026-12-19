#pragma once

#include "engine/background_job.hpp"
#include "engine/render_targets.hpp"

#include <cstddef>
#include <vector>

namespace engine {
struct OctreeNode;

struct OctreeNodePool {
    std::size_t chunk_size = 0;
    std::size_t remaining = 0;
    std::vector<std::vector<OctreeNode>> chunks;
    std::vector<OctreeNode*> free_nodes;

    OctreeNodePool() = default;
    OctreeNodePool(OctreeNodePool const&) = delete;
    OctreeNodePool& operator=(OctreeNodePool const&) = delete;
    ~OctreeNodePool();
    OctreeNode* allocate();
};
}
