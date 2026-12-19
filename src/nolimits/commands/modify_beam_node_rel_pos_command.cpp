#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
ModifyBeamNodeRelPosCommand::ModifyBeamNodeRelPosCommand(Park* owner, std::int32_t new_coaster_index, SupportHandle const& modified_node,
                                                             float new_relative_position)
    : ParkCommand(owner), coaster_index(new_coaster_index), node(modified_node), relative_position(new_relative_position) {
    set_name("Modify Beam Node Position");
}
}
