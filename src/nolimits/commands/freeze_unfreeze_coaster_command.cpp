#include "nolimits/commands/freeze_unfreeze_coaster_command.hpp"

#include "engine/graphics_flush.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/input_block_scope.hpp"
#include "nolimits/park.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
engine::IntrusivePointer<NLCommand> FreezeUnfreezeCoasterCommand::create(Park* park, std::int32_t coaster_index, bool freeze) {
    auto* created = new FreezeUnfreezeCoasterCommand(park);
    created->coaster_index = coaster_index;
    created->freeze = freeze;
    return named_command(created, freeze ? "Freeze Coaster" : "Unfreeze Coaster");
}

bool FreezeUnfreezeCoasterCommand::execute(engine::JobState* job_state) {
    if (!park->coaster_index_valid(coaster_index)) {
        engine::log_warning("Freeze/Unfreeze Coaster: Invalid coaster index %d\n", coaster_index);
        return false;
    }
    auto const retained = park->retain_coaster(coaster_index);
    if (!freeze) {
        if (!retained->frozen) {
            return false;
        }
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        retained->unfreeze(*job_state);
        return true;
    }
    if (retained->frozen) {
        return false;
    }
    InputBlockScope const input_block;
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const visible = job_state->progress_visible();
    if (!visible) {
        engine::set_job_status(*job_state, "Freeze Coaster", engine::JobStatusStyle::plain);
    }
    auto step = job_state->begin_progress_step(100);
    step.set(0x5f, nullptr);
    retained->freeze(*job_state);
    step.set(5, nullptr);
    engine::flush_graphics_resources(job_state);
    if (!visible) {
        job_state->close_progress();
    }
    return true;
}

void FreezeUnfreezeCoasterCommand::undo(engine::JobState* job_state) {
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const retained = park->retain_coaster(coaster_index);
    if (freeze) {
        retained->unfreeze(*job_state);
    } else {
        retained->freeze(*job_state);
    }
}
}
