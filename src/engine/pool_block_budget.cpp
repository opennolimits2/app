#include "engine/pool_block_budget.hpp"

#include "engine/log_function.hpp"
#include "engine/memory_pool.hpp"
#include "engine/transparent_batch.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
TransparentBatch* PoolBlockBudget::allocate_pool_block(std::uint32_t size) const {
    auto const preferred = expected_bytes < used_bytes ? 0 : expected_bytes - used_bytes;
    if (verbose) {
        log_notice("PreferredSize: %zu", static_cast<std::size_t>(preferred));
    }
    auto& pools = memory_pools();
    TransparentBatch* block = nullptr;
    if (pools[0].block_size >= size && preferred <= pools[0].block_size) {
        if (verbose) {
            log_notice(" -> Pool%d\n", 0);
        }
        block = pools[0].take_block();
    }
    if (pools[1].block_size >= size && preferred <= pools[1].block_size) {
        if (verbose) {
            log_notice(" -> Pool%d\n", 1);
        }
        block = pools[1].take_block();
    }
    if (pools[2].block_size >= size) {
        if (verbose) {
            log_notice(" -> Pool%d\n", 2);
        }
        block = pools[2].take_block();
    }
    return block;
}
}
