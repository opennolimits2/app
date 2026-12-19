#include "nolimits/commands/connect_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t CLOSED_CIRCUIT_CHANGES = 0x10;

constexpr std::uint32_t SPECIAL_CONNECTION_CHANGES = 0x10;

constexpr std::uint32_t TRACK_POINT_CHANGES = 0x18;

constexpr std::uint64_t NO_PICK_ARGUMENT = static_cast<std::uint64_t>(-1);

constexpr std::int32_t NO_CONNECTION = -1;

constexpr double SINGLE_STEP = 1.0;

constexpr double DOUBLE_STEP = 2.0;

constexpr double HALF = 0.5;

void shift_track_points(CustomTrack& track, double step) {
    auto const count = static_cast<std::int32_t>(track.track_points.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const point = track.track_point(index);
        point->set_vertex_span_position(point->vertex_span_position + step);
    }
}
}

void ConnectCommand::restore_and_clear(RollPoint* roll_point, engine::IntrusivePointer<engine::RefObject>& memento) {
    roll_point->restore_pick_memento(memento.get());
    memento.reset();
}

ConnectCommand::ConnectCommand(Park* owner, std::int32_t coaster, std::int32_t second, std::int32_t third, std::int32_t fourth, std::int32_t fifth,
                                   std::int32_t sixth, std::int32_t seventh)
    : ParkCommand(owner),
      coaster_index(coaster),
      first_track_index(second),
      second_track_index(third),
      end_special_track_index(fourth),
      end_special_connection_index(fifth),
      start_special_track_index(sixth),
      start_special_connection_index(seventh) {
    set_name("Connect");
}

engine::IntrusivePointer<NLCommand> ConnectCommand::create(Park* park, std::int32_t coaster, std::int32_t second, std::int32_t third,
                                                           std::int32_t fourth, std::int32_t fifth, std::int32_t sixth, std::int32_t seventh) {
    return engine::IntrusivePointer<NLCommand>{new ConnectCommand(park, coaster, second, third, fourth, fifth, sixth, seventh)};
}

bool ConnectCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    if (first_track_index != NO_CONNECTION) {
        if (second_track_index != NO_CONNECTION) {
            if (first_track_index == second_track_index) {
                auto* const track = coaster->custom_track_at(first_track_index);
                track->close(true);
                track->vertex(0)->set_pick_selected(false, 0);
                auto const last = static_cast<std::int32_t>(track->vertices.size()) - 1;
                track->vertex(last)->set_pick_selected(false, 0);
                coaster->add_changes(CLOSED_CIRCUIT_CHANGES);
                closed_circuit = true;
                return true;
            }
            auto* const first = coaster->custom_track_at(first_track_index);
            auto* const second = coaster->custom_track_at(second_track_index);
            second_track_vertex_count = static_cast<std::int32_t>(second->vertices.size());
            auto const first_vertex_count = static_cast<std::int32_t>(first->vertices.size());
            for (std::uint32_t index = 0; first_vertex_count >= 1 && index != static_cast<std::uint32_t>(first_vertex_count); ++index) {
                ASSERT_VECTOR_INDEX(index, first->vertices.size());
                auto const* const vertex = first->vertices[index].get();
                second->add_vertex(static_cast<std::int32_t>(second->vertices.size()), vertex->position, vertex->strict,
                                   vertex->weight);
            }
            second_track_point_count = static_cast<std::int32_t>(second->track_points.size());
            auto const shift = static_cast<double>(static_cast<std::int32_t>(second_track_vertex_count));
            for (auto index = static_cast<std::int32_t>(first->track_points.size()) - 1; index >= 0; --index) {
                auto const point = engine::IntrusivePointer<TrackPoint>::retained(first->track_point(index));
                first->remove_track_point(index);
                point->set_vertex_span_position(point->vertex_span_position + shift);
                second->add_track_point(point.get());
            }
            if (auto const* const next_special = first->next_special_track; next_special != nullptr) {
                auto const connection = first->next_connection_index;
                first->set_next_special_track(nullptr, NO_CONNECTION);
                second->set_next_special_track(const_cast<NLSpecialTrack*>(next_special), connection);
                (const_cast<NLSpecialTrack*>(next_special))->connect_previous(connection, second);
            }
            segment_settings = first->segment_section_part().segment.settings;
            section_settings = first->segment_section_part().section.settings;
            first_track_start_roll_memento = first->start_roll_point->create_pick_memento(0, NO_PICK_ARGUMENT);
            second_track_end_roll_memento = second->end_roll_point->create_pick_memento(0, NO_PICK_ARGUMENT);
            first_track_end_roll_memento = first->end_roll_point->create_pick_memento(0, NO_PICK_ARGUMENT);
            coaster->remove_custom_track(first_track_index);
            coaster->add_changes(TRACK_POINT_CHANGES);
            merged_tracks = true;
            return true;
        }
        if (start_special_track_index != NO_CONNECTION) {
            auto* const track = coaster->custom_track_at(first_track_index);
            auto* const special = coaster->special_track_at_index(start_special_track_index);
            track->vertex(0)->set_pick_selected(false, 0);
            checked_connection(special->next_connections, start_special_connection_index).connection_selected = false;
            track->set_previous_special_track(special, start_special_connection_index);
            special->connect_next(start_special_connection_index, track);
            if (static_cast<std::uint32_t>(track->vertices.size()) == 2) {
                auto const* const vertex = track->vertex(0);
                auto const vertex_position = vertex->position;
                auto const connection_position = special->next_connection_position(start_special_connection_index);
                track->add_vertex(0, (vertex_position + connection_position) * HALF, false, 1.0);
                inserted_two_vertices = true;
            } else {
                inserted_two_vertices = false;
            }
            track->add_vertex(0, {.x = 0, .y = 0, .z = 0}, false, 1.0);
            shift_track_points(*track, !inserted_two_vertices ? SINGLE_STEP : DOUBLE_STEP);
            coaster->add_changes(TRACK_POINT_CHANGES);
            connected_start_to_special_track = true;
            return true;
        }
    }
    if (end_special_track_index == NO_CONNECTION || second_track_index == NO_CONNECTION) {
        return false;
    }
    auto* const second = coaster->custom_track_at(second_track_index);
    auto* const special = coaster->special_track_at_index(end_special_track_index);
    checked_connection(special->previous_connections, end_special_connection_index).connection_selected = false;
    second->vertex(static_cast<std::int32_t>(second->vertices.size()) - 1)->set_pick_selected(false, 0);
    special->connect_previous(end_special_connection_index, second);
    second->set_next_special_track(special, end_special_connection_index);
    if (static_cast<std::uint32_t>(second->vertices.size()) == 2) {
        auto const* const vertex = second->vertex(static_cast<std::int32_t>(second->vertices.size()) - 1);
        auto const vertex_position = vertex->position;
        auto const connection_position = special->previous_connection_position(end_special_connection_index);
        second->add_vertex(static_cast<std::int32_t>(second->vertices.size()), (vertex_position + connection_position) * HALF, false, 1.0);
        inserted_two_vertices = true;
    } else {
        inserted_two_vertices = false;
    }
    second->add_vertex(static_cast<std::int32_t>(second->vertices.size()), {.x = 0, .y = 0, .z = 0}, false, 1.0);
    coaster->add_changes(SPECIAL_CONNECTION_CHANGES);
    connected_end_to_special_track = true;
    return true;
}

void ConnectCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    if (closed_circuit) {
        closed_circuit = false;
        coaster->custom_track_at(first_track_index)->close(false);
        coaster->add_changes(CLOSED_CIRCUIT_CHANGES);
        return;
    }
    if (connected_start_to_special_track) {
        connected_start_to_special_track = false;
        auto* const track = coaster->custom_track_at(first_track_index);
        auto* const special = coaster->special_track_at_index(start_special_track_index);
        track->set_previous_special_track(nullptr, NO_CONNECTION);
        special->connect_next(start_special_connection_index, nullptr);
        track->remove_vertex(0);
        if (inserted_two_vertices) {
            track->remove_vertex(0);
        }
        shift_track_points(*track, !inserted_two_vertices ? -SINGLE_STEP : -DOUBLE_STEP);
        coaster->add_changes(TRACK_POINT_CHANGES);
        return;
    }
    if (connected_end_to_special_track) {
        connected_end_to_special_track = false;
        auto* const track = coaster->custom_track_at(second_track_index);
        auto* const special = coaster->special_track_at_index(end_special_track_index);
        special->connect_previous(end_special_connection_index, nullptr);
        track->set_next_special_track(nullptr, NO_CONNECTION);
        if (inserted_two_vertices) {
            track->remove_vertex(static_cast<std::int32_t>(track->vertices.size()) - 1);
        }
        track->remove_vertex(static_cast<std::int32_t>(track->vertices.size()) - 1);
        coaster->add_changes(SPECIAL_CONNECTION_CHANGES);
        return;
    }
    if (!merged_tracks) {
        return;
    }
    merged_tracks = false;
    coaster->add_custom_track(first_track_index);
    auto* const first = coaster->custom_track_at(first_track_index);
    auto* const second = coaster->custom_track_at(second_track_index);
    for (auto index = static_cast<std::int64_t>(static_cast<std::int32_t>(second->vertices.size())) - 1;
         index + 1 > static_cast<std::int64_t>(second_track_vertex_count); --index) {
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), second->vertices.size());
        auto const* const vertex = second->vertices[static_cast<std::size_t>(index)].get();
        first->add_vertex(0, vertex->position, vertex->strict, vertex->weight);
    }
    if (auto const* const next_special = second->next_special_track; next_special != nullptr) {
        auto const connection = second->next_connection_index;
        second->set_next_special_track(nullptr, NO_CONNECTION);
        first->set_next_special_track(const_cast<NLSpecialTrack*>(next_special), connection);
        (const_cast<NLSpecialTrack*>(next_special))->connect_previous(connection, first);
    }
    for (auto count = static_cast<std::int32_t>(second->track_points.size()); count > second_track_point_count;) {
        --count;
        auto const point = engine::IntrusivePointer<TrackPoint>::retained(second->track_point(count));
        second->remove_track_point(count);
        point->set_vertex_span_position(point->vertex_span_position - static_cast<double>(second_track_vertex_count));
        first->add_track_point(point.get());
    }
    for (auto count = static_cast<std::int32_t>(second->vertices.size()); count > second_track_vertex_count;) {
        --count;
        second->remove_vertex(count);
    }
    first->segment_section_part().segment.settings = segment_settings;
    first->segment_section_part().section.apply_settings(section_settings);
    restore_and_clear(first->start_roll_point.get(), first_track_start_roll_memento);
    restore_and_clear(second->end_roll_point.get(), second_track_end_roll_memento);
    restore_and_clear(first->end_roll_point.get(), first_track_end_roll_memento);
    coaster->add_changes(TRACK_POINT_CHANGES);
}
}
