#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
MoveSupportBeamNodeBetweenBeamsCommand::MoveSupportBeamNodeBetweenBeamsCommand(Park* owner, std::int32_t new_coaster_index,
                                                                                   SupportHandle const& moved_node, std::int32_t target_beam_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), node(moved_node), new_beam_index(target_beam_index) {
    set_name("Move Beam Node");
}
}
