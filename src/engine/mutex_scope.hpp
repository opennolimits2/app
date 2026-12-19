#pragma once

#include "engine/mutex.hpp"

namespace engine {
struct MutexScope {
    Mutex& mutex;

    explicit MutexScope(Mutex& held) : mutex(held) {
        mutex.lock();
    }

    MutexScope(MutexScope const&) = delete;
    MutexScope& operator=(MutexScope const&) = delete;

    ~MutexScope() {
        mutex.unlock();
    }
};
}
