#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct FlattenTerrainCommand : ParkCommand {
    bool all = false;
    std::unique_ptr<TerrainEditRecord> record;

    FlattenTerrainCommand(Park* owner, bool all_vertices);
    ~FlattenTerrainCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
