#include "nolimits/commands/special_track_change_style_offset_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"

namespace nolimits {
bool SpecialTrackChangeStyleOffsetCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& special_track = *coaster->special_track_at_index(special_track_index);
    previous_position = special_track.placement_position;
    engine::Vector3<double> const position{
        .x = offset.x + previous_position.x,
        .y = offset.y + previous_position.y,
        .z = previous_position.z + 0.0,
    };
    special_track.set_placement(position, special_track.placement_rotation);
    return true;
}

void SpecialTrackChangeStyleOffsetCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& special_track = *coaster->special_track_at_index(special_track_index);
    special_track.set_placement(previous_position, special_track.placement_rotation);
}
}
