#pragma once

#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct MoveSupportBeamNodeBetweenBeamsCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    SupportHandle node;
    std::int32_t new_beam_index = 0;

    MoveSupportBeamNodeBetweenBeamsCommand(Park* owner, std::int32_t new_coaster_index, SupportHandle const& moved_node, std::int32_t target_beam_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
