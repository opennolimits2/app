#include "nolimits/commands/generate_final_wooden_supports_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
GenerateFinalWoodenSupportsCommand::GenerateFinalWoodenSupportsCommand(Park* owner, std::int32_t new_coaster_index, bool new_clear_previous)
    : ParkCommand(owner), coaster_index(new_coaster_index), clear_previous(new_clear_previous) {
    set_name("Generate Wooden Supports");
}
}
