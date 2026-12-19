#include "nolimits/commands/undo_until_marker_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/command_receiver.hpp"

namespace nolimits {
bool UndoUntilMarkerCommand::execute(engine::JobState*) {
    return true;
}

void UndoUntilMarkerCommand::undo(engine::JobState*) {}
}
