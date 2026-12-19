#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct SegmentSettingsCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    bool first_execution = true;
    bool mixed_styles = false;
    std::vector<SegmentSettingsRecord> previous_settings;
    std::vector<SegmentSettingsRecord> applied_settings;

    SegmentSettingsCommand(Park* owner, std::int32_t index);
    ~SegmentSettingsCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
