#include "nolimits/commands/replace_terrain_command.hpp"

#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <utility>

namespace nolimits {
ReplaceTerrainCommand::ReplaceTerrainCommand(Park* owner, TerrainOwner& replacement, char const* name)
    : ParkCommand(owner), incoming(std::move(replacement)) {
    set_name(name);
}

bool ReplaceTerrainCommand::execute(engine::JobState*) {
    TerrainOwner replacement(std::move(incoming));
    TerrainOwner previous = park->replace_terrain(replacement);
    outgoing = std::move(previous);
    return true;
}

void ReplaceTerrainCommand::undo(engine::JobState*) {
    TerrainOwner replacement(std::move(outgoing));
    TerrainOwner previous = park->replace_terrain(replacement);
    incoming = std::move(previous);
}

engine::IntrusivePointer<NLCommand> ReplaceTerrainCommand::create(Park* park, TerrainOwner& terrain, char const* name) {
    TerrainOwner replacement(std::move(terrain));
    return engine::IntrusivePointer<NLCommand>{new ReplaceTerrainCommand(park, replacement, name)};
}
}
