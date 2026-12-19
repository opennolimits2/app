#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/terrain_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;

struct TerrainSettingsCommand : ParkCommand {
    TerrainSettings next;
    TerrainSettings previous;

    TerrainSettingsCommand(Park* owner, TerrainSettings const& next, TerrainSettings const& previous);
    static engine::IntrusivePointer<NLCommand> create(Park* park);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void apply(engine::JobState* job_state, TerrainSettings const* settings);
};

}
