#pragma once

namespace engine {

struct SpinLock {
    bool busy = false;

    void lock();
    void unlock();
};

}
