#include "nolimits/command_receiver.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/compound_command.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace nolimits {
void CommandReceiver::execute(engine::JobState* job_state, NLCommand* executed_command) {
    if (executing) {
        return;
    }
    executing = true;
    {
        auto const kept_command = engine::IntrusivePointer<NLCommand>::retained(executed_command);
        auto const records = recording != 0;
        if (records) {
            record_command(executed_command);
        }
        if (executed_command->execute(job_state)) {
            command_executed(executed_command, false);
            if (records && executed_command->undo_until_marker) {
                collapse_until_marker(executed_command);
            } else if (records) {
                merge_with_previous(executed_command);
            }
        } else if (records) {
            pop_undo_command();
            ASSERT(undo_levels != 0);
            --undo_levels;
        }
        undo_state_changed();
    }
    executing = false;
}

void CommandReceiver::record_command(NLCommand* executed_command) {
    auto const size = undo_commands.size();
    ASSERT(size >= undo_levels);
    for (auto remaining = size - undo_levels; remaining != 0; --remaining) {
        undo_commands.pop_back();
    }
    undo_commands.push_back(engine::IntrusivePointer<NLCommand>::retained(executed_command));
    auto const marked = std::any_of(undo_commands.begin(), undo_commands.end(), [](auto const& entry) { return entry->undo_marker; });
    if (marked || undo_commands.size() <= maximum_undo_levels) {
        ++undo_levels;
    } else {
        std::rotate(undo_commands.begin(), undo_commands.begin() + 1, undo_commands.end());
        undo_commands.pop_back();
    }
    ASSERT(undo_levels == undo_commands.size());
}

void CommandReceiver::set_maximum_undo_levels(std::size_t levels) {
    if (levels == maximum_undo_levels) {
        return;
    }
    if (levels < maximum_undo_levels) {
        if (std::any_of(undo_commands.begin(), undo_commands.end(), [](auto const& entry) { return entry->undo_marker; })) {
            engine::log_warning("Cannot change max undo levels because command receiver has undo marker\n");
            return;
        }
        while (levels < undo_commands.size()) {
            if (undo_levels != 0) {
                --undo_levels;
            }
            undo_commands.erase(undo_commands.begin());
        }
    }
    maximum_undo_levels = levels;
}

void CommandReceiver::collapse_until_marker(NLCommand* executed_command) {
    auto marker = undo_levels;
    for (;;) {
        if (marker == 0) {
            return;
        }
        if (undo_commands[marker - 1]->undo_marker) {
            break;
        }
        --marker;
    }
    auto const marker_index = marker - 1;
    auto* const compound = new CompoundCommand(this, executed_command->name());
    for (auto position = marker_index; position < undo_levels; ++position) {
        compound->add(undo_commands[position].get());
    }
    while (undo_levels > marker_index) {
        ASSERT(!undo_commands.empty());
        undo_commands.pop_back();
        ASSERT(undo_levels != 0);
        --undo_levels;
    }
    undo_commands.push_back(engine::IntrusivePointer<NLCommand>(compound));
    ++undo_levels;
}

void CommandReceiver::merge_with_previous(NLCommand* executed_command) {
    if (undo_commands.size() < 2) {
        return;
    }
    if (undo_commands.back().get() != executed_command) {
        return;
    }
    auto* const previous = undo_commands[undo_commands.size() - 2].get();
    ASSERT(previous != executed_command);
    if (!executed_command->merge(previous)) {
        return;
    }
    pop_undo_command();
    ASSERT(undo_levels != 0);
    --undo_levels;
}

void CommandReceiver::undo(engine::JobState* job_state) {
    ASSERT(undo_levels != 0);
    ASSERT(undo_levels <= undo_commands.size());
    {
        auto const undone = undo_commands[undo_levels - 1];
        --undo_levels;
        undone->undo_with_sub_commands(job_state);
        command_executed(undone.get(), true);
    }
    undo_state_changed();
}

void CommandReceiver::redo(engine::JobState* job_state) {
    ASSERT(undo_levels < undo_commands.size());
    {
        auto const redone = undo_commands[undo_levels];
        ++undo_levels;
        if (redone->execute(job_state)) {
            command_executed(redone.get(), false);
        }
    }
    undo_state_changed();
}

void CommandReceiver::undo_until(engine::JobState* job_state, NLCommand* last_undone) {
    for (;;) {
        auto const begin = undo_commands.begin();
        auto const end = begin + static_cast<std::ptrdiff_t>(undo_levels);
        if (std::find_if(begin, end, [last_undone](auto const& entry) { return entry.get() == last_undone; }) == end) {
            return;
        }
        undo(job_state);
    }
}

void CommandReceiver::clear_redo() {
    if (undo_levels >= undo_commands.size()) {
        return;
    }
    do {
        undo_commands.pop_back();
    } while (undo_levels < undo_commands.size());
    undo_state_changed();
}

void CommandReceiver::pop_undo_command() {
    ASSERT(!undo_commands.empty());
    undo_commands.pop_back();
}

void CommandReceiver::clear() {
    while (!undo_commands.empty()) {
        pop_undo_command();
    }
    undo_levels = 0;
}

CommandReceiver::~CommandReceiver() {
    clear();
}

bool CommandReceiver::can_undo() const {
    return undo_levels != 0;
}

bool CommandReceiver::can_redo() const {
    return undo_levels < undo_commands.size();
}

char const* CommandReceiver::undo_name() const {
    ASSERT(undo_levels != 0);
    ASSERT(undo_levels <= undo_commands.size());
    return undo_commands[undo_levels - 1]->name();
}

char const* CommandReceiver::redo_name() const {
    ASSERT(undo_levels < undo_commands.size());
    return undo_commands[undo_levels]->name();
}

void CommandReceiver::undo_state_changed() {}

void CommandReceiver::command_executed(NLCommand*, bool) {}
}
