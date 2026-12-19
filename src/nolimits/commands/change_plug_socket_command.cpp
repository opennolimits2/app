#include "nolimits/commands/change_plug_socket_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection_access.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 0x10;
}

ChangePlugSocketCommand::ChangePlugSocketCommand(Park* owner, std::int32_t coaster, std::int32_t special_track, std::int32_t first_connection,
                                                 std::int32_t second_connection, bool plug_connection)
    : ParkCommand(owner),
      coaster_index(coaster),
      special_track_index(special_track),
      first_connection_index(first_connection),
      second_connection_index(second_connection),
      plug(plug_connection) {
    set_name("Change Plug/Socket");
}

void ChangePlugSocketCommand::connect(NLSpecialTrack* special_track, CustomTrack* first_track, CustomTrack* second_track) const {
    if (plug) {
        if (second_track != nullptr) {
            second_track->set_previous_special_track(special_track, second_connection_index);
        }
        if (first_track != nullptr) {
            first_track->set_previous_special_track(special_track, first_connection_index);
        }
        special_track->connect_next(first_connection_index, first_track);
        special_track->connect_next(second_connection_index, second_track);
        return;
    }
    if (second_track != nullptr) {
        second_track->set_next_special_track(special_track, second_connection_index);
    }
    if (first_track != nullptr) {
        first_track->set_next_special_track(special_track, first_connection_index);
    }
    special_track->connect_previous(first_connection_index, first_track);
    special_track->connect_previous(second_connection_index, second_track);
}

bool ChangePlugSocketCommand::execute(engine::JobState*) {
    if (first_connection_index == second_connection_index) {
        return false;
    }
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto const& connections = plug ? special_track->next_connections : special_track->previous_connections;
    auto* const first_track = static_cast<CustomTrack*>(checked_connection(connections, first_connection_index).track);
    auto* const second_track = static_cast<CustomTrack*>(checked_connection(connections, second_connection_index).track);
    if (first_track == nullptr && second_track == nullptr) {
        return false;
    }
    first_track_index = coaster->index_of_custom_track(first_track);
    second_track_index = coaster->index_of_custom_track(second_track);
    connect(special_track, second_track, first_track);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

void ChangePlugSocketCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto* const first_track = first_track_index != -1 ? coaster->custom_track_at(first_track_index) : nullptr;
    auto* const second_track = second_track_index != -1 ? coaster->custom_track_at(second_track_index) : nullptr;
    connect(special_track, first_track, second_track);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
}
}
