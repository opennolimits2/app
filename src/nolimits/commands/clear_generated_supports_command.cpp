#include "nolimits/commands/clear_generated_supports_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
ClearGeneratedSupportsCommand::ClearGeneratedSupportsCommand(Park* owner, std::int32_t index) : ParkCommand(owner), coaster_index(index) {
    set_name("Clear Generated Supports");
}

void ClearGeneratedSupportsCommand::undo(engine::JobState*) {
}
}
