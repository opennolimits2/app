#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/runnable.hpp"

#include <cstdint>
#include <functional>
#include <thread>

namespace engine {

enum class ThreadPriority : std::uint8_t {
    lowest = 0,
    low = 1,
    normal = 2,
    high = 3,
    highest = 4,
    time_critical = 5,
};

struct Thread {
    IntrusivePointer<Runnable> runnable;
    ThreadPriority priority = ThreadPriority::normal;
    bool started = false;
    std::thread handle;

    Thread() = default;
    explicit Thread(Runnable* runnable_object);
    explicit Thread(std::function<void()> const& function);
    ~Thread();
    Thread(Thread const&) = delete;
    Thread& operator=(Thread const&) = delete;
    void start();
    void set_priority(ThreadPriority new_priority);
    void join();
    void set_function(std::function<void()> const& function);

    static void* run(void* thread);
};

}
