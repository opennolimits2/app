#include "engine/semaphore.hpp"

#include <cstdint>
#include <mutex>

namespace engine {
Semaphore::Semaphore(std::int32_t maximum, std::int32_t initial) : count(initial), maximum_count(maximum) {}

void Semaphore::wait() {
    std::unique_lock guard(mutex);
    while (count == 0) {
        waiters = waiters + 1;
        condition.wait(guard);
        waiters = waiters - 1;
    }
    count = count - 1;
    if (waiters != 0) {
        condition.notify_one();
    }
}

void Semaphore::post() {
    std::unique_lock guard(mutex);
    while (count == maximum_count) {
        waiters = waiters + 1;
        condition.wait(guard);
        waiters = waiters - 1;
    }
    count = count + 1;
    if (waiters != 0) {
        condition.notify_one();
    }
}
}
