#include "nolimits/commands/delete_coaster_command.hpp"

#include "engine/gui/gui.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/input_block_scope.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
bool DeleteCoasterCommand::execute(engine::JobState* job_state) {
    coaster = park->retain_coaster(coaster_index);
    was_selected = false;
    if (editor_instance != nullptr) {
        was_selected = editor_instance->coaster.get() == coaster.get();
    }
    was_frozen = coaster->frozen;
    if (was_frozen) {
        coaster->unfreeze(*job_state);
    }
    park->remove_coaster(coaster.get());
    coaster->unbuild();
    if (!was_selected || editor_instance == nullptr) {
        return true;
    }
    if (static_cast<std::int32_t>(park->coasters.size()) < 1) {
        editor_instance->set_coaster(nullptr);
        return true;
    }
    auto const first_listed = editor_instance->retain_first_listed_coaster();
    editor_instance->set_coaster(first_listed.get());
    return true;
}

void DeleteCoasterCommand::undo(engine::JobState* job_state) {
    park->insert_coaster(coaster_index, coaster.get());
    coaster->finish_freeze(*job_state);
    if (was_frozen) {
        InputBlockScope const input_block;
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        engine::set_job_status(*job_state, "Freeze coaster", engine::JobStatusStyle::plain);
        coaster->freeze(*job_state);
        job_state->close_progress();
    }
    if (was_selected && editor_instance != nullptr) {
        editor_instance->set_coaster(coaster.get());
    }
    coaster.reset();
}
}
