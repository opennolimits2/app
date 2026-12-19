#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/terrain_owner.hpp"

namespace nolimits {
struct ReplaceTerrainCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, TerrainOwner& terrain, char const* name);

    TerrainOwner incoming;
    TerrainOwner outgoing;

    ReplaceTerrainCommand(Park* owner, TerrainOwner& replacement, char const* name);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
