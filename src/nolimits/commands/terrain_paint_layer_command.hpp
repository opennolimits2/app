#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainPaintLayerCommand : ParkCommand {
    std::unique_ptr<TerrainEditRecord> record;
    bool executed = false;

    explicit TerrainPaintLayerCommand(Park* owner);
    ~TerrainPaintLayerCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void paint(TerrainGridIndex hit, bool circular, bool absolute, std::int32_t layer, std::int32_t influence_size, float strength);
};
}
