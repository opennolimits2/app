#pragma once

#include "engine/background_job.hpp"

namespace nolimits {
struct DynamicSkyboxComputation;

struct DynamicSkyboxRunnable : engine::BackgroundJob {
    DynamicSkyboxComputation* computation = nullptr;

    void run() override;
};
}
