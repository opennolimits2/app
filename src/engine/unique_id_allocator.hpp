#pragma once

#include "engine/spin_lock.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct UniqueIdAllocator {
    std::vector<bool> used_ids;
    SpinLock lock;

    static UniqueIdAllocator& instance();
};

}
