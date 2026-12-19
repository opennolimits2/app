#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct ChangeRollPointCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t roll_point_index = 0;
    double angle = 0;
    bool vertical = false;
    bool strict = false;
    double previous_angle = 0;
    bool previous_vertical = false;
    bool previous_strict = false;

    bool execute(engine::JobState*) override;
    void undo(engine::JobState*) override;
};
}
