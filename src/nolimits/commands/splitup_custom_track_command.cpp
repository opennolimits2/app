#include "nolimits/commands/splitup_custom_track_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/park.hpp"

#include <cstdint>

namespace nolimits {
SplitupCustomTrackCommand::SplitupCustomTrackCommand(Park* owner, std::int32_t coaster, std::int32_t track, std::int32_t vertex)
    : ParkCommand(owner), coaster_index(coaster), track_index(track), vertex_index(vertex) {
    set_name("Splitup");
}

SplitupCustomTrackCommand::~SplitupCustomTrackCommand() = default;
}
