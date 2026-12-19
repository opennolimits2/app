#pragma once

#include "engine/vector.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>

namespace nolimits {
struct ChangeHideForSceneObjectInstanceCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    std::int32_t instance_index = 0;
    bool hidden = false;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
