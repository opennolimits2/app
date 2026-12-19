#pragma once

#include "engine/timer.hpp"

namespace engine {

struct CreatedTimer {
    Timer* timer = nullptr;

    CreatedTimer() = default;
    explicit CreatedTimer(Timer* created) : timer(created) {}
    CreatedTimer(CreatedTimer const&) = delete;
    CreatedTimer& operator=(CreatedTimer const&) = delete;

    ~CreatedTimer() {}
};

}
