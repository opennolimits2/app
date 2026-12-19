#pragma once

#include "engine/event.hpp"
#include "engine/thread.hpp"

#include <cstdint>

namespace engine {
struct ParallelCompletion {
    std::int32_t pending = 0;
    Event event;

    void expect(std::int32_t arrivals) noexcept;
    void arrive() noexcept;
    void arrive_and_wait() noexcept;
};
}
