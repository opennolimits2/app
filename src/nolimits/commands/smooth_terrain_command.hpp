#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct SmoothTerrainCommand : ParkCommand {
    std::int32_t influence_size = 0;
    bool all = false;
    std::unique_ptr<TerrainEditRecord> record;

    SmoothTerrainCommand(Park* owner, bool all_vertices, std::int32_t influence_size);
    ~SmoothTerrainCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
