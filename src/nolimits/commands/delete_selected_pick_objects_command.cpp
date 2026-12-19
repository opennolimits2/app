#include "nolimits/commands/delete_selected_pick_objects_command.hpp"

#include "engine/allege.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/delete_selected_pick_objects_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
using DeleteSceneObjectInstancePrimitive = DeleteSelectedPickObjectsCommand::DeleteSceneObjectInstancePrimitive;

using DeleteVertexPrimitive = DeleteSelectedPickObjectsCommand::DeleteVertexPrimitive;

using DisconnectClosedCircuitPrimitive = DeleteSelectedPickObjectsCommand::DisconnectClosedCircuitPrimitive;

using DeleteCustomTrackPrimitive = DeleteSelectedPickObjectsCommand::DeleteCustomTrackPrimitive;

using DeleteSpecialTrackPrimitive = DeleteSelectedPickObjectsCommand::DeleteSpecialTrackPrimitive;

using MoveTrackPointPrimitive = DeleteSelectedPickObjectsCommand::MoveTrackPointPrimitive;

namespace {
constexpr std::uint32_t VERTEX_CHANGES = 1;

constexpr std::uint32_t TRACK_POINT_CHANGES = 8;

constexpr std::uint32_t CLOSED_CIRCUIT_CHANGES = 0x10;

constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 2;

constexpr std::uint32_t CUSTOM_TRACK_CHANGES = 4;
}

bool DeleteSelectedPickObjectsCommand::contains_entry(std::vector<DeletionEntry> const& entries, DeletionTarget target, std::int32_t outer, std::int32_t middle, std::int32_t inner) {
    for (auto const& entry : entries) {
        if (entry.target == target && entry.outer_index == outer && entry.middle_index == middle && entry.inner_index == inner) {
            return true;
        }
    }
    return false;
}

double DeleteSelectedPickObjectsCommand::interpolated_span_position(double span, double from, double weight, double to) {
    return (span - from) * weight + to;
}

DeleteSceneObjectInstancePrimitive::DeleteSceneObjectInstancePrimitive(Park* owner, SceneObjectInstance* deleted_instance,
                                                                       std::int32_t new_instance_index)
    : ParkCommand(owner), instance(engine::IntrusivePointer<SceneObjectInstance>::retained(deleted_instance)), instance_index(new_instance_index) {
    set_name("Delete Scene Object Instance");
}

DeleteSceneObjectInstancePrimitive::~DeleteSceneObjectInstancePrimitive() = default;

bool DeleteSceneObjectInstancePrimitive::execute(engine::JobState*) {
    park->remove_scene_object_instance(instance_index);
    return true;
}

void DeleteSceneObjectInstancePrimitive::undo(engine::JobState*) {
    park->insert_scene_object_instance(instance_index, instance.get());
}

DeleteVertexPrimitive::DeleteVertexPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, std::int32_t new_vertex_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), track_index(new_track_index), vertex_index(new_vertex_index) {
    set_name("Delete Vertex");
}

DeleteVertexPrimitive::~DeleteVertexPrimitive() = default;

bool DeleteVertexPrimitive::execute(engine::JobState*) {
    ASSERT(memento.get() == nullptr);
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(track_index);
    auto* const vertex = track->vertex(vertex_index);
    memento = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(vertex));
    track->remove_vertex(vertex_index);
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

void DeleteVertexPrimitive::undo(engine::JobState*) {
    ASSERT(memento.get() != nullptr);
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(track_index);
    track->insert_vertex(vertex_index, static_cast<NLVertex*>(memento.get()));
    memento.reset();
    coaster->add_changes(VERTEX_CHANGES);
}

DisconnectClosedCircuitPrimitive::DisconnectClosedCircuitPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), track_index(new_track_index) {
    set_name("Disconnect Closed Circuit");
}

bool DisconnectClosedCircuitPrimitive::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(track_index)->close(false);
    coaster->add_changes(CLOSED_CIRCUIT_CHANGES);
    return true;
}

void DisconnectClosedCircuitPrimitive::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(track_index)->close(true);
    coaster->add_changes(CLOSED_CIRCUIT_CHANGES);
}

DeleteCustomTrackPrimitive::DeleteCustomTrackPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), track_index(new_track_index) {
    set_name("Delete Custom Track");
}

bool DeleteCustomTrackPrimitive::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(track_index);
    ASSERT(track->vertices.size() == 0);
    ASSERT(track->track_points.size() == 0);
    auto& part = track->segment_section_part();
    segment_settings = part.segment.settings;
    section_settings = part.section.settings;
    start_roll_point_memento = track->start_roll_point->create_pick_memento(0, ~std::uint64_t{0});
    end_roll_point_memento = track->end_roll_point->create_pick_memento(0, ~std::uint64_t{0});
    coaster->remove_custom_track(track_index);
    coaster->add_changes(CUSTOM_TRACK_CHANGES);
    return true;
}

void DeleteCustomTrackPrimitive::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->add_custom_track(track_index);
    auto* const track = coaster->custom_track_at(track_index);
    auto& part = track->segment_section_part();
    part.segment.settings = segment_settings;
    part.section.apply_settings(section_settings);
    track->start_roll_point->restore_pick_memento(start_roll_point_memento.get());
    start_roll_point_memento.reset();
    track->end_roll_point->restore_pick_memento(end_roll_point_memento.get());
    end_roll_point_memento.reset();
    coaster->add_changes(CUSTOM_TRACK_CHANGES);
}

DeleteSpecialTrackPrimitive::DeleteSpecialTrackPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), special_track_index(new_special_track_index) {
    set_name("Delete Special Track");
}

DeleteSpecialTrackPrimitive::~DeleteSpecialTrackPrimitive() {
}

bool DeleteSpecialTrackPrimitive::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    special_track = coaster->remove_special_track(special_track_index);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

void DeleteSpecialTrackPrimitive::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->insert_special_track(special_track_index, special_track);
    coaster->add_changes(SPECIAL_TRACK_CHANGES);
}

MoveTrackPointPrimitive::MoveTrackPointPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, std::int32_t new_point_index,
                                                 double new_position, double previous_position)
    : ParkCommand(owner),
      coaster_index(new_coaster_index),
      track_index(new_track_index),
      point_index(new_point_index),
      new_span_position(new_position),
      previous_span_position(previous_position) {
    set_name("Move Track Point");
}

bool MoveTrackPointPrimitive::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(track_index)->track_point(point_index)->set_vertex_span_position(new_span_position);
    coaster->add_changes(TRACK_POINT_CHANGES);
    return true;
}

void MoveTrackPointPrimitive::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(track_index)->track_point(point_index)->set_vertex_span_position(previous_span_position);
    coaster->add_changes(TRACK_POINT_CHANGES);
}

DeleteSelectedPickObjectsCommand::~DeleteSelectedPickObjectsCommand() = default;

void DeleteSelectedPickObjectsCommand::add_entry(DeletionTarget target, std::int32_t outer_index, std::int32_t middle_index, std::int32_t inner_index) {
    entries.emplace_back(target, outer_index, middle_index, inner_index);
}

void DeleteSelectedPickObjectsCommand::undo(engine::JobState*) {
}
}
