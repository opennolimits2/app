#include "nolimits/commands/splitup_plug_socket_command.hpp"

#include <cstdint>

namespace nolimits {
SplitupPlugSocketCommand::SplitupPlugSocketCommand(Park* owner, std::int32_t coaster, std::int32_t special_track, std::int32_t connection, bool plug_connection)
    : ParkCommand(owner), coaster_index(coaster), special_track_index(special_track), connection_index(connection), plug(plug_connection) {
    set_name("Splitup");
}
}
