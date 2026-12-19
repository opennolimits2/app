#pragma once

#include "engine/runnable.hpp"
#include "engine/semaphore.hpp"

#include <cstdint>

namespace engine {
struct BackgroundJobRunnable : Runnable {
    explicit BackgroundJobRunnable(std::int32_t index);
    void run() override;

    std::int32_t queue_index = 0;
};
}
