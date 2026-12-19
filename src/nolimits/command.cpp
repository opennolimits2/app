#include "nolimits/commands/undo_marker_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
void NLCommand::pop_sub_commands(std::vector<engine::IntrusivePointer<NLCommand>>& commands, engine::JobState* job_state) {
    while (!commands.empty()) {
        commands.back()->undo_with_sub_commands(job_state);
        commands.pop_back();
    }
}

bool NLCommand::add_executed(std::vector<engine::IntrusivePointer<NLCommand>>& commands, engine::JobState* job_state, NLCommand* added) {
    auto const executed = added->execute(job_state);
    if (executed) {
        commands.push_back(engine::IntrusivePointer<NLCommand>::retained(added));
    }
    return executed;
}

NLCommand::NLCommand() = default;

NLCommand::~NLCommand() = default;

void NLCommand::set_name(char const* text) {
    name_text.assign(text);
}

char const* NLCommand::name() const {
    if (name_text.empty()) {
        return "Command";
    }
    return name_text.c_str();
}

bool NLCommand::merge(NLCommand*) {
    return false;
}

void NLCommand::undo_with_sub_commands(engine::JobState* job_state) {
    pop_sub_commands(following_commands, job_state);
    this->undo(job_state);
    pop_sub_commands(preceding_commands, job_state);
}

bool NLCommand::add_following(engine::JobState* job_state, NLCommand* following) {
    return add_executed(following_commands, job_state, following);
}

void NLCommand::append_following_commands(NLCommand const& source) {
    following_commands.insert(following_commands.end(), source.following_commands.begin(), source.following_commands.end());
}

bool NLCommand::add_preceding(engine::JobState* job_state, NLCommand* preceding) {
    return add_executed(preceding_commands, job_state, preceding);
}

engine::IntrusivePointer<NLCommand> create_undo_marker_command() {
    auto* created = new UndoMarkerCommand;
    created->undo_marker = true;
    return engine::IntrusivePointer<NLCommand>{created};
}
}
