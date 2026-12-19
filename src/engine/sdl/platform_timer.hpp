#pragma once

#include "engine/timer.hpp"

#include <array>
#include <cstdint>

namespace engine::sdl {
struct PlatformTimer : Timer {
    PlatformTimer(TimerCallback callback, std::uint32_t interval_milliseconds);
    ~PlatformTimer() override;
    void start() override;
    void stop() override;
    static void fire(std::uint32_t fired_timer_id);

    TimerCallback callback = nullptr;
    void* timer_object = nullptr;
    void* timer = nullptr;
    std::uint32_t interval_milliseconds = 0;
    std::uint32_t timer_id = 0;
    bool running = false;
};
}
