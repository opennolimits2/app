#include "engine/event.hpp"

#include <mutex>

namespace engine {
void Event::wait() noexcept {
    std::unique_lock lock{mutex};
    while (!signaled) {
        condition.wait(lock);
    }
    signaled = false;
}

void Event::signal() noexcept {
    {
        std::lock_guard lock{mutex};
        signaled = true;
    }
    condition.notify_one();
}
}
