#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"

#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct NLCommand;
struct CommandReceiver;

struct CompoundCommand : NLCommand {
    std::vector<CompoundCommandEntry> entries;
    CommandReceiver* receiver = nullptr;

    CompoundCommand(CommandReceiver* owner, char const* name);
    ~CompoundCommand() override;
    void add(NLCommand* added);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
