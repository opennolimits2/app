#pragma once

#include "engine/mutex.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct TempMemoryBlock {
    TempMemoryBlock* next = nullptr;
    std::byte* buffer = nullptr;
    std::size_t size = 0;
    bool in_use = false;
};

TempMemoryBlock& temp_memory_blocks();
Mutex& temp_memory_lock();
}
