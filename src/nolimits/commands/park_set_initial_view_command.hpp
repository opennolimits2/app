#pragma once

#include "engine/vector.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/park_commands.hpp"

namespace nolimits {
struct ParkSetInitialViewCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    InitialView view{};
    InitialView previous_view{};

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
