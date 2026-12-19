#pragma once

#include <cstdint>
#include <vector>

namespace engine {
struct TransparentBatch;

struct PoolBlockBudget {
    std::uint64_t expected_bytes;
    std::uint64_t used_bytes;
    bool verbose;

    TransparentBatch* allocate_pool_block(std::uint32_t size) const;
};
}
