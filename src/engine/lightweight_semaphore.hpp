#pragma once

#include "engine/event.hpp"

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace engine {

struct LightweightSemaphore {
    std::int32_t count = 0;
    Event event;

    void wait();
    void post();
};

}
