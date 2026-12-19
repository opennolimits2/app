#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct ChangeTrackTriggerPropertiesCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t trigger_point_index = 0;
    std::string trigger_name;
    TriggerType trigger_type{};
    std::string previous_trigger_name;
    TriggerType previous_trigger_type{};

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
