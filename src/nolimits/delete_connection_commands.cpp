#include "nolimits/commands/delete_plug_connection_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/delete_socket_connection_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 0x10;
}

bool DeleteSocketConnectionCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto* const track = checked_connection(special_track->previous_connections, connection_index).track;
    track_index = coaster->index_of_custom_track(track);
    special_track->connect_previous(connection_index, nullptr);
    (static_cast<CustomTrack*>(track))->set_next_special_track(nullptr, -1);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

void DeleteSocketConnectionCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const custom_track = coaster->custom_track_at(track_index);
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    special_track->connect_previous(connection_index, custom_track);
    custom_track->set_next_special_track(special_track, connection_index);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
}

bool DeletePlugConnectionCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto* const track = checked_connection(special_track->next_connections, connection_index).track;
    track_index = coaster->index_of_custom_track(track);
    special_track->connect_next(connection_index, nullptr);
    (static_cast<CustomTrack*>(track))->set_previous_special_track(nullptr, -1);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

void DeletePlugConnectionCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const custom_track = coaster->custom_track_at(track_index);
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    special_track->connect_next(connection_index, custom_track);
    custom_track->set_previous_special_track(special_track, connection_index);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
}
}
