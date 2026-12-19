#include "engine/memory_pool.hpp"

#include "engine/transparent_batch.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::array<std::uint32_t, 3> MEMORY_POOL_BLOCK_SIZES = {0x600, 0xc000, 0x60000};

}

MemoryPool::MemoryPool(std::uint32_t size) : block_size(size) {}

MemoryPool::~MemoryPool() = default;

TransparentBatch* MemoryPool::take_block() {
    std::unique_ptr<TransparentBatch> block;
    if (!free_blocks.empty()) {
        block = std::move(free_blocks.back());
        free_blocks.pop_back();
    } else {
        block.reset(new TransparentBatch{.capacity = block_size, .vertex_data = std::vector<std::byte>(block_size)});
    }
    return allocated_blocks.emplace_back(std::move(block)).get();
}

void MemoryPool::recycle_blocks() {
    std::move(allocated_blocks.rbegin(), allocated_blocks.rend(), std::back_inserter(free_blocks));
    allocated_blocks.clear();
}

void MemoryPool::release_blocks() {
    free_blocks.clear();
    allocated_blocks.clear();
}

void recycle_memory_pool_blocks() {
    for (auto& pool : memory_pools()) {
        pool.recycle_blocks();
    }
}

void release_memory_pools() {
    for (auto& pool : memory_pools()) {
        pool.release_blocks();
    }
}

std::array<MemoryPool, 3>& memory_pools() {
    static std::array<MemoryPool, 3> pools = {
        MemoryPool(MEMORY_POOL_BLOCK_SIZES[0]),
        MemoryPool(MEMORY_POOL_BLOCK_SIZES[1]),
        MemoryPool(MEMORY_POOL_BLOCK_SIZES[2]),
    };
    return pools;
}

}
