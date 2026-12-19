#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>

namespace nolimits {
struct FreezeUnfreezeCoasterCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, bool freeze);

    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    bool freeze = false;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
