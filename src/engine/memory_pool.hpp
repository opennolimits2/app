#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct TransparentBatch;

struct MemoryPool {
    std::vector<std::unique_ptr<TransparentBatch>> free_blocks;
    std::vector<std::unique_ptr<TransparentBatch>> allocated_blocks;
    std::uint32_t block_size = 0;

    explicit MemoryPool(std::uint32_t size);
    ~MemoryPool();
    TransparentBatch* take_block();
    void recycle_blocks();
    void release_blocks();
};

std::array<MemoryPool, 3>& memory_pools();
void recycle_memory_pool_blocks();
void release_memory_pools();
}
