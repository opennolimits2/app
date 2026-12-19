#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
ChangeBeamStartOrEndNodeCommand::ChangeBeamStartOrEndNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index,
                                                                     bool new_at_end, std::int32_t free_node_index)
    : ParkCommand(owner),
      coaster_index(new_coaster_index),
      beam_index(new_beam_index),
      at_end(new_at_end),
      new_node(SupportHandle{.type = SupportHandleType::free_node, .index = free_node_index, .sub_index = 0, .rail_index = 0}) {
    set_name("Change node of beam");
}
}
