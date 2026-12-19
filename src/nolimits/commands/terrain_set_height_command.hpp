#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainSetHeightCommand : ParkCommand {
    float height = 0;
    bool all = false;
    std::unique_ptr<TerrainEditRecord> record;

    TerrainSetHeightCommand(Park* owner, bool all_vertices, float new_height);
    ~TerrainSetHeightCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
