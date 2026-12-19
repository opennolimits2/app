#pragma once

#include "nolimits/commands/park_command.hpp"

#include <cstdint>

namespace nolimits {
struct DeleteSocketConnectionCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;
    std::int32_t connection_index = 0;
    std::int32_t track_index = 0;

    DeleteSocketConnectionCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index, std::int32_t new_connection_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
