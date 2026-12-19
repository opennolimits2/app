#pragma once

#include "engine/background_job.hpp"
#include "engine/procedural_water_bump_helper.hpp"

namespace engine {
struct WaterBumpComputeJob : engine::BackgroundJob {
    engine::ProceduralWaterBumpHelper::Impl* owner = nullptr;
    float time = 0;

    void run() override;
};
}
