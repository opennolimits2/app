#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/semaphore.hpp"

#include <functional>

namespace engine {
struct FuncBackgroundJob : BackgroundJob {
    std::function<void()> function;

    explicit FuncBackgroundJob(std::function<void()> const& job_function);
    void run() override;
};
}
