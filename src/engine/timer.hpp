#pragma once

#include <cstdint>

namespace engine {

using TimerCallback = void (*)(std::uint32_t time);

struct Timer {
    virtual ~Timer() = default;
    virtual void start() = 0;
    virtual void stop() = 0;
};

}
