#include "nolimits/commands/switch_track_special_track_change_style_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"

namespace nolimits {
bool SwitchTrackSpecialTrackChangeStyleCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->apply_switch_motion(special_track_index, motion);
    return true;
}

void SwitchTrackSpecialTrackChangeStyleCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->apply_switch_motion(special_track_index, previous_motion);
}
}
