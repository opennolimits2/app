#pragma once

#include <cstddef>
#include <cstdint>
#include <semaphore>
#include <thread>

namespace engine {

struct Mutex {
    std::int32_t lock_count = 0;
    std::counting_semaphore<> waiting{0};
    std::int32_t spin_count = 0;
    std::thread::id owner = {};
    std::int32_t recursion_count = 0;

    Mutex();
    explicit Mutex(std::int32_t spins);
    Mutex(Mutex const&) = delete;
    Mutex& operator=(Mutex const&) = delete;

    void lock();
    bool try_lock();
    void unlock();
    void acquire();
    void release();
};

std::int32_t& single_processor_state();

}
