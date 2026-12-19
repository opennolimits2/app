#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>

namespace nolimits {
struct SplitupPlugSocketCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;
    std::int32_t connection_index = 0;
    std::int32_t track_index = -1;
    bool plug = false;

    SplitupPlugSocketCommand(Park* owner, std::int32_t coaster, std::int32_t special_track, std::int32_t connection, bool plug_connection);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
