#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainAutopaintCommand : ParkCommand {
    std::unique_ptr<TerrainEditRecord> record;
    std::int32_t influence_size = 0;
    bool all = false;
    bool clear_manual_layers = false;

    TerrainAutopaintCommand(Park* owner, bool all_vertices, bool clear_manual_layers, std::int32_t influence_size);
    ~TerrainAutopaintCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
