#pragma once

#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct ModifyBeamNodeRelPosCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    SupportHandle node;
    float relative_position = 0;
    float previous_relative_position = 0;

    ModifyBeamNodeRelPosCommand(Park* owner, std::int32_t new_coaster_index, SupportHandle const& modified_node, float new_relative_position);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
