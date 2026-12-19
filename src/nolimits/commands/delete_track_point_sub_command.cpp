#include "nolimits/commands/delete_track_point_sub_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t TRACK_POINT_CHANGES = 8;
}

DeleteTrackPointSubCommand::DeleteTrackPointSubCommand(Park* owner_park, TrackPoint* deleted_track_point)
    : ParkCommand(owner_park), track_point(engine::IntrusivePointer<TrackPoint>::retained(deleted_track_point)) {
    if (deleted_track_point != nullptr) {
        support_point = deleted_track_point->as_support_track_point();
    }
    set_name("Delete Track Point");
}

DeleteTrackPointSubCommand::~DeleteTrackPointSubCommand() = default;

bool DeleteTrackPointSubCommand::execute(engine::JobState* job_state) {
    auto* const base_track = track_point->base_track;
    auto* const owner_coaster = const_cast<NLCoaster*>(base_track->coaster());
    auto const coaster = engine::IntrusivePointer<NLCoaster>::retained(owner_coaster);
    coaster_index = park->coaster_index(owner_coaster);
    track_index = owner_coaster->index_of_base_track(base_track);
    point_index = base_track->track_point_index(track_point.get());
    if (support_point != nullptr) {
        std::vector<Support*> deleted_supports{static_cast<Support*>(support_point->rail_connector.get())};
        delete_supports(job_state, coaster_index, owner_coaster->supports.get(), deleted_supports);
    }
    base_track->remove_track_point(point_index);
    owner_coaster->add_changes(TRACK_POINT_CHANGES);
    return true;
}

void DeleteTrackPointSubCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(track_index));
    auto const& tracks = coaster->tracks;
    ASSERT_VECTOR_INDEX(position, tracks.size());
    tracks[position].base_track->insert_track_point(point_index, track_point.get());
    coaster->add_changes(TRACK_POINT_CHANGES);
}
}
