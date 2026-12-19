#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;

struct SetEndRollCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    double angle = 0;
    double previous_angle = 0;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    bool vertical = false;
    bool previous_vertical = false;
    bool strict = false;
    bool previous_strict = false;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
