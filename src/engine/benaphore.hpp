#pragma once

#include "engine/semaphore.hpp"

#include <cstdint>

namespace engine {

struct Benaphore {
    std::int32_t count = 0;
    Semaphore semaphore;

    Benaphore();
    Benaphore(Benaphore const&) = delete;
    Benaphore& operator=(Benaphore const&) = delete;

    void lock();
    void unlock();
};

}
