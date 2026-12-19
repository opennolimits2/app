#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct ImportCoasterCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, NLCoaster* coaster);

    using ParkCommand::ParkCommand;
    engine::IntrusivePointer<NLCoaster> coaster;
    std::int32_t previously_selected_coaster_index = -1;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
