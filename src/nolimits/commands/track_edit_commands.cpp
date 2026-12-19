#include "nolimits/commands/track_edit_commands.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/roll_point.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t ROLL_POINT_CHANGES = 8;
}

bool SetEndRollCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& roll_point = *coaster->custom_track_at(custom_track_index)->end_roll_point;
    if (roll_point.angle_in_degrees == angle && roll_point.vertical == vertical && roll_point.strict == strict) {
        return false;
    }
    previous_angle = roll_point.angle_in_degrees;
    previous_vertical = roll_point.vertical;
    previous_strict = roll_point.strict;
    roll_point.angle_in_degrees = angle;
    roll_point.vertical = vertical;
    roll_point.strict = strict;
    coaster->add_changes(ROLL_POINT_CHANGES);
    return true;
}

void SetEndRollCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& roll_point = *coaster->custom_track_at(custom_track_index)->end_roll_point;
    roll_point.angle_in_degrees = previous_angle;
    roll_point.vertical = previous_vertical;
    roll_point.strict = previous_strict;
    coaster->add_changes(ROLL_POINT_CHANGES);
}
}
