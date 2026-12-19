#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct Add4DParameterPointCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    double vertex_span_position = 0;
    double parameter = 0;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t inserted_index = -1;
    bool select = false;
    bool first_execution = true;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
