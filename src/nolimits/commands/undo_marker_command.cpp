#include "nolimits/commands/undo_marker_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
bool UndoMarkerCommand::execute(engine::JobState*) {
    name_text.assign("Add UndoMarker");
    return true;
}

void UndoMarkerCommand::undo(engine::JobState*) {}
}
