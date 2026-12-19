#include "nolimits/commands/compound_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
CompoundCommand::CompoundCommand(CommandReceiver* owner, char const* name) : receiver(owner) {
    name_text.assign(name);
}

void CompoundCommand::add(NLCommand* added) {
    if (added == nullptr) {
        return;
    }
    entries.push_back({.command = engine::IntrusivePointer<NLCommand>::retained(added), .executed = 1});
}

bool CompoundCommand::execute(engine::JobState* job_state) {
    auto executed_any = false;
    for (auto& entry : entries) {
        auto* const executed_command = entry.command.get();
        auto const executed = executed_command->execute(job_state);
        entry.executed = executed ? 1 : 0;
        if (!executed) {
            continue;
        }
        if (receiver == nullptr) {
            executed_any = true;
            continue;
        }
        receiver->command_executed(executed_command, false);
        executed_any = executed_any || entry.executed != 0;
    }
    return executed_any;
}

void CompoundCommand::undo(engine::JobState* job_state) {
    for (auto index = entries.size(); index != 0;) {
        --index;
        auto const& entry = entries[index];
        if (entry.executed == 0) {
            continue;
        }
        auto* const undone = entry.command.get();
        undone->undo_with_sub_commands(job_state);
        if (receiver != nullptr) {
            receiver->command_executed(undone, true);
        }
    }
}

CompoundCommand::~CompoundCommand() = default;
}
