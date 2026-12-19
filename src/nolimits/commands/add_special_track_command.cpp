#include "nolimits/commands/add_special_track_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 2;
}

bool AddSpecialTrackCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->add_special_track(special_track_type);
    auto* const special_track = coaster->special_track_at_index(static_cast<std::int32_t>(coaster->special_tracks.size()) - 1);
    special_track->set_placement(position, rotation);
    std::uint32_t const changes = SPECIAL_TRACK_CHANGES;
    coaster->add_changes(changes);
    return true;
}

void AddSpecialTrackCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    {
        auto const removed = coaster->remove_special_track(static_cast<std::int32_t>(coaster->special_tracks.size()) - 1);
    }
    std::uint32_t const changes = SPECIAL_TRACK_CHANGES;
    coaster->add_changes(changes);
}
}
