#include "engine/spin_lock.hpp"

#include "engine/system.hpp"

#include <atomic>
#include <cstddef>

namespace engine {
void SpinLock::lock() {
    while (std::atomic_ref{busy}.exchange(true, std::memory_order_acquire)) {
        System::pause_instruction();
    }
}

void SpinLock::unlock() {
    std::atomic_ref{busy}.store(false, std::memory_order_release);
}
}
