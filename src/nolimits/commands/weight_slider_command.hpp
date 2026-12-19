#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct WeightSliderCommand : ExtendedModifyParkCommand {
    using ExtendedModifyParkCommand::ExtendedModifyParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = -1;
    std::int32_t vertex_index = -1;
    float previous_weight = 1;
    float weight = 1;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void start_modifying() override;
    void modify_to(double value) override;
    void stop_modifying() override;
};
}
