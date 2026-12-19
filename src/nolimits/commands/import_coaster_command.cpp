#include "nolimits/commands/import_coaster_command.hpp"

#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
engine::IntrusivePointer<NLCommand> ImportCoasterCommand::create(Park* park, NLCoaster* coaster) {
    auto* created = new ImportCoasterCommand(park);
    created->coaster = engine::IntrusivePointer<NLCoaster>::retained(coaster);
    return named_command(created, "Import Coaster");
}

namespace {
constexpr std::int32_t NO_PREVIOUS_COASTER = -1;
}

bool ImportCoasterCommand::execute(engine::JobState* job_state) {
    park->insert_coaster(static_cast<std::int32_t>(park->coasters.size()), coaster.get());
    coaster->finish_freeze(*job_state);
    previously_selected_coaster_index = NO_PREVIOUS_COASTER;
    if (editor_instance != nullptr) {
        if (editor_instance->coaster != nullptr) {
            previously_selected_coaster_index = park->coaster_index(editor_instance->coaster.get());
        }
        editor_instance->set_coaster(coaster.get());
    }
    coaster.reset();
    return true;
}

void ImportCoasterCommand::undo(engine::JobState*) {
    if (editor_instance != nullptr) {
        engine::IntrusivePointer<NLCoaster> previous;
        if (previously_selected_coaster_index != NO_PREVIOUS_COASTER) {
            previous = park->retain_coaster(previously_selected_coaster_index);
        }
        editor_instance->set_coaster(previous.get());
    }
    coaster = park->retain_coaster(static_cast<std::int32_t>(park->coasters.size() - 1));
    park->remove_coaster(coaster.get());
    coaster->unbuild();
}
}
