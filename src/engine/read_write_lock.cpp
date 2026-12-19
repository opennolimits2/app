#include "engine/read_write_lock.hpp"

namespace engine {
void ReadWriteLock::lock_for_reading() {
    lock.lock_shared();
}

void ReadWriteLock::unlock_after_reading() {
    lock.unlock_shared();
}

void ReadWriteLock::lock_for_writing() {
    lock.lock();
}

void ReadWriteLock::unlock_after_writing() {
    lock.unlock();
}
}
