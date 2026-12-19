#pragma once

#include "nolimits/command.hpp"

namespace engine {
struct JobState;
}

namespace nolimits {
struct NLCommand;

struct UndoUntilMarkerCommand : NLCommand {
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
