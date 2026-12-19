#include "engine/benaphore.hpp"

#include <atomic>

namespace engine {
Benaphore::Benaphore() : semaphore(1, 0) {}

void Benaphore::lock() {
    if (std::atomic_ref{count}.fetch_add(1, std::memory_order_acquire) >= 1) {
        semaphore.wait();
    }
}

void Benaphore::unlock() {
    if (std::atomic_ref{count}.fetch_add(-1, std::memory_order_release) >= 2) {
        semaphore.post();
    }
}
}
