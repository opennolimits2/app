#pragma once

#include "engine/vector.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct SpecialTrackChangeStyleOffsetCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    engine::Vector2<double> offset;
    engine::Vector3<double> previous_position;
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
