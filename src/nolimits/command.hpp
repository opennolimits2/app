#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {

struct JobState;

}

namespace nolimits {

struct NLCommand;
struct CommandReceiver;
struct ObservedObject;

struct NLCommand : engine::RefObject {
    virtual bool execute(engine::JobState* job_state) = 0;
    virtual bool merge(NLCommand* previous);
    virtual void undo(engine::JobState* job_state) = 0;

    std::vector<engine::IntrusivePointer<NLCommand>> following_commands;
    std::vector<engine::IntrusivePointer<NLCommand>> preceding_commands;
    std::string name_text;
    bool undo_marker = false;
    bool undo_until_marker = false;

    NLCommand();
    ~NLCommand() override;
    void set_name(char const* text);
    char const* name() const;
    void undo_with_sub_commands(engine::JobState* job_state);
    bool add_following(engine::JobState* job_state, NLCommand* following);
    void append_following_commands(NLCommand const& source);
    bool add_preceding(engine::JobState* job_state, NLCommand* preceding);

private:
    static void pop_sub_commands(std::vector<engine::IntrusivePointer<NLCommand>>& commands, engine::JobState* job_state);
    static bool add_executed(std::vector<engine::IntrusivePointer<NLCommand>>& commands, engine::JobState* job_state, NLCommand* added);
};

struct CompoundCommandEntry {
    engine::IntrusivePointer<NLCommand> command;
    bool executed = false;
};

engine::IntrusivePointer<NLCommand> create_undo_marker_command();
}
