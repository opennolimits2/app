#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct Change4DParameterCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    double parameter = 0;
    double previous_parameter = 0;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t point_index = 0;

    bool execute(engine::JobState*) override;
    void undo(engine::JobState*) override;
};
}
