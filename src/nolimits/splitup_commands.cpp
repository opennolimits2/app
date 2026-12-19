#include "nolimits/commands/splitup_custom_track_command.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/commands/splitup_plug_socket_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"
#include "nolimits/splitup_commands.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t NO_CONNECTION = -1;
constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 0x10;
constexpr std::uint32_t TRACK_SPLIT_CHANGES = 0x15;
constexpr std::uint64_t NO_PICK_ARGUMENT = static_cast<std::uint64_t>(-1);

void restore_track_point_mementos(std::vector<TrackPointMemento>& mementos, CustomTrack& track) {
    for (auto const& entry : mementos) {
        auto* const point = static_cast<TrackPoint*>(entry.track_point.get());
        track.add_track_point(point);
        point->restore_pick_memento(entry.memento.get());
    }
    mementos.clear();
}

void copy_vertex(CustomTrack& destination, NLVertex const* vertex) {
    destination.add_vertex(static_cast<std::int32_t>(destination.vertices.size()), vertex->position, vertex->strict,
                           vertex->weight);
}

}

void RollPoint::copy_state_from(RollPoint* source) {
    auto memento = source->create_pick_memento(0, NO_PICK_ARGUMENT);
    restore_pick_memento(memento.get());
}

namespace {

void copy_track_settings(CustomTrack& destination, CustomTrack& source) {
    destination.segment_section_part().segment.settings = source.segment_section_part().segment.settings;
    destination.segment_section_part().section.apply_settings(source.segment_section_part().section.settings);
}

void remove_all_track_points(CustomTrack& track) {
    for (auto index = static_cast<std::int32_t>(track.track_points.size()) - 1; index >= 0; --index) {
        track.remove_track_point(index);
    }
}
}

void SplitupCustomTrackCommand::insert_front(TrackPoint* point) {
    track_point_mementos.insert(track_point_mementos.begin(),
                                TrackPointMemento{.track_point = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(point)),
                                                  .memento = point->create_pick_memento(0, NO_PICK_ARGUMENT)});
}

bool SplitupCustomTrackCommand::execute(engine::JobState* job_state) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const track = coaster->custom_track_at(track_index);
    auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
    if (track->closed_circuit) {
        closed_circuit = true;
        track->close(false);
        coaster->add_custom_track(static_cast<std::int32_t>(coaster->custom_tracks.size()));
        auto* const new_track = coaster->custom_track_at(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
        new_track->start_roll_point->copy_state_from(track->start_roll_point.get());
        new_track->end_roll_point->copy_state_from(track->end_roll_point.get());
        copy_track_settings(*new_track, *track);
        for (auto index = vertex_index; index < vertex_count; ++index) {
            copy_vertex(*new_track, track->vertex(index));
        }
        for (std::int32_t index = 0; index < vertex_index; ++index) {
            copy_vertex(*new_track, track->vertex(index));
        }
        auto const last_vertex_position = static_cast<double>(vertex_count - 1);
        for (auto index = static_cast<std::int32_t>(track->track_points.size()) - 1; index >= 0; --index) {
            auto* const point = track->track_point(index);
            auto const held = engine::IntrusivePointer<TrackPoint>::retained(point);
            insert_front(point);
            auto const span = point->vertex_span_position;
            auto const move_to_new_track = [&] {
                track->remove_track_point(index);
            };
            auto const delete_support = [&] {
                auto* const support_point = point->as_support_track_point();
                if (support_point == nullptr) {
                    return;
                }
                std::vector<Support*> supports_to_delete{static_cast<Support*>(support_point->rail_connector.get())};
                static_cast<ParkCommand*>(this)->delete_supports(job_state, coaster_index, coaster->supports.get(), supports_to_delete);
            };
            if (vertex_index == 0) {
                if (span >= 0.0 && span <= last_vertex_position) {
                    move_to_new_track();
                    new_track->add_track_point(point);
                } else {
                    delete_support();
                }
                continue;
            }
            if (span >= static_cast<double>(vertex_index)) {
                move_to_new_track();
                point->set_vertex_span_position(point->vertex_span_position - static_cast<double>(vertex_index));
                new_track->add_track_point(point);
            } else if (span <= static_cast<double>(vertex_index - 1)) {
                move_to_new_track();
                point->set_vertex_span_position(point->vertex_span_position + static_cast<double>(vertex_count - vertex_index));
                new_track->add_track_point(point);
            } else {
                delete_support();
            }
        }
        coaster->remove_custom_track(track_index);
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return true;
    }
    if (vertex_index == 0) {
        auto* const special_track = const_cast<NLSpecialTrack*>(track->previous_special_track);
        if (special_track == nullptr) {
            return false;
        }
        auto const connection = track->previous_connection_index;
        track->set_previous_special_track(nullptr, NO_CONNECTION);
        special_track->connect_next(connection, nullptr);
        disconnected_previous_special_track = true;
        previous_special_track_index = coaster->special_track_index(special_track);
        previous_connection_index = connection;
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return true;
    }
    if (vertex_index == vertex_count - 1) {
        auto* const special_track = const_cast<NLSpecialTrack*>(track->next_special_track);
        if (special_track == nullptr) {
            return false;
        }
        auto const connection = track->next_connection_index;
        track->set_next_special_track(nullptr, NO_CONNECTION);
        special_track->connect_previous(connection, nullptr);
        disconnected_next_special_track = true;
        next_special_track_index = coaster->special_track_index(special_track);
        next_connection_index = connection;
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return true;
    }
    split_in_middle = true;
    coaster->add_custom_track(static_cast<std::int32_t>(coaster->custom_tracks.size()));
    auto* const new_track = coaster->custom_track_at(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
    for (auto index = vertex_index; index < vertex_count; ++index) {
        copy_vertex(*new_track, track->vertex(index));
    }
    for (auto index = vertex_count - 1; index > vertex_index; --index) {
        track->remove_vertex(index);
    }
    if (auto* const next_special_track = const_cast<NLSpecialTrack*>(track->next_special_track); next_special_track != nullptr) {
        auto const connection = track->next_connection_index;
        track->set_next_special_track(nullptr, NO_CONNECTION);
        new_track->set_next_special_track(next_special_track, connection);
        next_special_track->connect_previous(connection, new_track);
    }
    for (auto index = static_cast<std::int32_t>(track->track_points.size()) - 1; index >= 0; --index) {
        auto* const point = track->track_point(index);
        insert_front(point);
        if (point->vertex_span_position >= static_cast<double>(vertex_index)) {
            auto const held = engine::IntrusivePointer<TrackPoint>::retained(point);
            track->remove_track_point(index);
            point->set_vertex_span_position(point->vertex_span_position - static_cast<double>(vertex_index));
            new_track->add_track_point(point);
        }
    }
    coaster->add_changes(TRACK_SPLIT_CHANGES);
    return true;
}

void SplitupCustomTrackCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    if (closed_circuit) {
        closed_circuit = false;
        coaster->add_custom_track(track_index);
        auto* const track = coaster->custom_track_at(track_index);
        auto* const last_track = coaster->custom_track_at(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
        track->start_roll_point->copy_state_from(last_track->start_roll_point.get());
        track->end_roll_point->copy_state_from(last_track->end_roll_point.get());
        copy_track_settings(*track, *last_track);
        auto const vertex_count = static_cast<std::int32_t>(last_track->vertices.size());
        for (std::int32_t offset = 0; offset < vertex_index; ++offset) {
            copy_vertex(*track, last_track->vertex(vertex_count + offset - vertex_index));
        }
        for (auto index = vertex_index; index < vertex_count; ++index) {
            copy_vertex(*track, last_track->vertex(index - vertex_index));
        }
        track->close(true);
        coaster->remove_custom_track(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
        remove_all_track_points(*last_track);
        restore_track_point_mementos(track_point_mementos, *track);
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return;
    }
    if (split_in_middle) {
        split_in_middle = false;
        auto* const last_track = coaster->custom_track_at(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
        auto* const track = coaster->custom_track_at(track_index);
        if (auto* const next_special_track = const_cast<NLSpecialTrack*>(last_track->next_special_track); next_special_track != nullptr) {
            auto const connection = last_track->next_connection_index;
            last_track->set_next_special_track(nullptr, NO_CONNECTION);
            next_special_track->connect_previous(connection, track);
            track->set_next_special_track(next_special_track, connection);
        }
        auto const vertex_count = static_cast<std::int32_t>(last_track->vertices.size());
        for (std::int32_t index = 1; vertex_count >= 2 && index != vertex_count; ++index) {
            copy_vertex(*track, last_track->vertex(index));
        }
        remove_all_track_points(*track);
        remove_all_track_points(*last_track);
        restore_track_point_mementos(track_point_mementos, *track);
        coaster->remove_custom_track(static_cast<std::int32_t>(coaster->custom_tracks.size()) - 1);
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return;
    }
    if (disconnected_previous_special_track) {
        auto* const track = coaster->custom_track_at(track_index);
        auto* const special_track = coaster->special_track_at_index(previous_special_track_index);
        track->set_previous_special_track(special_track, previous_connection_index);
        special_track->connect_next(previous_connection_index, track);
        coaster->add_changes(TRACK_SPLIT_CHANGES);
        return;
    }
    if (disconnected_next_special_track) {
        auto* const track = coaster->custom_track_at(track_index);
        auto* const special_track = coaster->special_track_at_index(next_special_track_index);
        track->set_next_special_track(special_track, next_connection_index);
        special_track->connect_previous(next_connection_index, track);
        coaster->add_changes(TRACK_SPLIT_CHANGES);
    }
}

bool SplitupPlugSocketCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto* const track = checked_connection(plug ? special_track->next_connections : special_track->previous_connections, connection_index).track;
    if (track == nullptr) {
        return false;
    }
    track_index = coaster->index_of_custom_track(track);
    if (plug) {
        (static_cast<CustomTrack*>(track))->set_previous_special_track(nullptr, NO_CONNECTION);
        special_track->connect_next(connection_index, nullptr);
    } else {
        (static_cast<CustomTrack*>(track))->set_next_special_track(nullptr, NO_CONNECTION);
        special_track->connect_previous(connection_index, nullptr);
    }
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

void SplitupPlugSocketCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    auto* const track = coaster->custom_track_at(track_index);
    if (plug) {
        track->set_previous_special_track(special_track, connection_index);
        special_track->connect_next(connection_index, track);
    } else {
        track->set_next_special_track(special_track, connection_index);
        special_track->connect_previous(connection_index, track);
    }
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
}

}
