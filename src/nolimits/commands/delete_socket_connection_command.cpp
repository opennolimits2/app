#include "nolimits/commands/delete_socket_connection_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"

#include <cstdint>

namespace nolimits {
DeleteSocketConnectionCommand::DeleteSocketConnectionCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index,
                                                                 std::int32_t new_connection_index)
    : ParkCommand(owner),
      coaster_index(new_coaster_index),
      special_track_index(new_special_track_index),
      connection_index(new_connection_index),
      track_index(-1) {
    set_name("Delete Socket Connection");
}
}
