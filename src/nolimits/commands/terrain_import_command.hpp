#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/terrain_commands.hpp"

#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainImportCommand : ParkCommand {
    std::vector<TerrainHeightEntry> entries;
    std::unique_ptr<TerrainEditRecord> record;

    TerrainImportCommand(Park* owner, std::vector<TerrainHeightEntry> const& source);
    ~TerrainImportCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
