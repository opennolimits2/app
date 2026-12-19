#pragma once

#include <shared_mutex>

namespace engine {

struct ReadWriteLock {
    std::shared_mutex lock;

    ReadWriteLock() = default;
    ReadWriteLock(ReadWriteLock const&) = delete;
    ReadWriteLock& operator=(ReadWriteLock const&) = delete;

    void lock_for_reading();
    void unlock_after_reading();
    void lock_for_writing();
    void unlock_after_writing();
};

}
