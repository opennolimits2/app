#pragma once

#include "engine/background_job.hpp"
#include "engine/view_state.hpp"
#include "engine/visible_object.hpp"
#include "nolimits/terrain.hpp"

namespace nolimits {
struct TerrainViewJob : engine::BackgroundJob {
    engine::ViewState view;
    engine::VisibleObjectList plant_batches;
    Terrain* terrain = nullptr;

    explicit TerrainViewJob(Terrain& owning_terrain);
    ~TerrainViewJob() override;
    void run() override;
};
}
