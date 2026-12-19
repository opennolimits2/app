#pragma once

#include <condition_variable>
#include <mutex>

namespace engine {
struct Event {
    std::mutex mutex;
    std::condition_variable condition;
    bool signaled = false;

    void wait() noexcept;
    void signal() noexcept;
};
}
