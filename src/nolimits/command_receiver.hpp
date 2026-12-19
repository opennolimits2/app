#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct NLCommand;

struct CommandReceiver {
    std::size_t undo_levels = 0;
    std::size_t maximum_undo_levels = 20;
    std::vector<engine::IntrusivePointer<NLCommand>> undo_commands;
    bool recording = true;
    bool executing = false;

    virtual ~CommandReceiver() = 0;
    virtual void undo_state_changed();
    virtual void command_executed(NLCommand* command, bool undone);
    void clear();
    void set_maximum_undo_levels(std::size_t levels);
    void pop_undo_command();
    bool can_undo() const;
    bool can_redo() const;
    char const* undo_name() const;
    char const* redo_name() const;
    void execute(engine::JobState* job_state, NLCommand* executed_command);
    void undo(engine::JobState* job_state);
    void redo(engine::JobState* job_state);
    void undo_until(engine::JobState* job_state, NLCommand* last_undone);
    void clear_redo();
    void record_command(NLCommand* executed_command);
    void collapse_until_marker(NLCommand* executed_command);
    void merge_with_previous(NLCommand* executed_command);
};
}
