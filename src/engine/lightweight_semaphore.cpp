#include "engine/lightweight_semaphore.hpp"

#include "engine/event.hpp"

#include <atomic>
#include <mutex>

namespace engine {
void LightweightSemaphore::wait() {
    if (std::atomic_ref{count}.fetch_sub(1, std::memory_order_acq_rel) > 0) {
        return;
    }
    std::unique_lock lock{event.mutex};
    while (!event.signaled) {
        event.condition.wait(lock);
    }
    event.signaled = false;
}

void LightweightSemaphore::post() {
    if (std::atomic_ref{count}.fetch_add(1, std::memory_order_acq_rel) >= 0) {
        return;
    }
    {
        std::lock_guard lock{event.mutex};
        event.signaled = true;
    }
    event.condition.notify_one();
}
}
