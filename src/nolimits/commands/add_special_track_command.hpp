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
struct AddSpecialTrackCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    engine::Vector3<double> position;
    engine::Vector3<double> rotation;
    std::int32_t coaster_index = 0;
    SpecialTrackType special_track_type = SpecialTrackType::none;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
