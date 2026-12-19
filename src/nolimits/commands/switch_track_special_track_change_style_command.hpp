#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct SwitchTrackSpecialTrackChangeStyleCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;
    SwitchMotion previous_motion = SwitchMotion::shift;
    SwitchMotion motion = SwitchMotion::shift;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
