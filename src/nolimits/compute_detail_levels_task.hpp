#pragma once

#include "engine/background_job.hpp"
#include "engine/view_state.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>

namespace nolimits {
struct ComputeDetailLevelsTask {
    Terrain const* terrain = nullptr;
    TerrainDetailLevel* levels = nullptr;
    engine::ViewState const* view = nullptr;
    float maximum_level = 0;

    void compute(std::int32_t const& begin, std::int32_t const& end) const;
};
}
