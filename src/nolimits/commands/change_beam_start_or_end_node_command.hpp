#pragma once

#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct ChangeBeamStartOrEndNodeCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t beam_index = 0;
    bool at_end = false;
    SupportHandle new_node;
    SupportHandle previous_node;

    ChangeBeamStartOrEndNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index, bool new_at_end,
                                      std::int32_t free_node_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
