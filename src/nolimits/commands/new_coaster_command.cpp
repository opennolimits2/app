#include "nolimits/commands/new_coaster_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t NO_PREVIOUS_COASTER = -1;
}

NewCoasterCommand::NewCoasterCommand(Park* owner, char const* text) : ParkCommand(owner), name(text) {
    set_name("New Coaster");
}

bool NewCoasterCommand::execute(engine::JobState* job_state) {
    engine::IntrusivePointer<NLCoaster> const created(new NLCoaster);
    auto& coaster = *created;
    coaster.set_name(name);
    park->insert_coaster(static_cast<std::int32_t>(park->coasters.size()), &coaster);
    previous_coaster_index = NO_PREVIOUS_COASTER;
    if (auto* const editor = editor_instance.get(); editor != nullptr) {
        if (editor->coaster != nullptr) {
            previous_coaster_index = park->coaster_index(editor->coaster.get());
        }
        editor->set_coaster(&coaster);
    }
    coaster.finish_freeze(*job_state);
    return true;
}

void NewCoasterCommand::undo(engine::JobState*) {
    if (auto* const editor = editor_instance.get(); editor != nullptr) {
        engine::IntrusivePointer<NLCoaster> previous;
        if (previous_coaster_index != NO_PREVIOUS_COASTER) {
            previous = park->retain_coaster(previous_coaster_index);
        }
        editor_instance->set_coaster(previous.get());
    }
    auto const last = park->retain_coaster(static_cast<std::int32_t>(park->coasters.size() - 1));
    last->unbuild();
    park->remove_coaster(last.get());
}
}
