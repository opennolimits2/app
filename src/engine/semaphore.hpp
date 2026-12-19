#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace engine {

struct Semaphore {
    std::mutex mutex;
    std::condition_variable condition;
    std::int32_t count = 0;
    std::int32_t waiters = 0;
    std::int32_t maximum_count = 0;

    Semaphore(std::int32_t maximum, std::int32_t initial);
    Semaphore(Semaphore const&) = delete;
    Semaphore& operator=(Semaphore const&) = delete;

    void wait();
    void post();
};

}
