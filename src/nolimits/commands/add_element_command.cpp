#include "nolimits/commands/add_element_command.hpp"

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/commands/add_roll_point_command.hpp"
#include "nolimits/commands/add_track_trigger_point_command.hpp"
#include "nolimits/commands/add_vertex_command.hpp"
#include "nolimits/commands/deselect_vertex_command.hpp"
#include "nolimits/commands/track_edit_commands.hpp"
#include "nolimits/commands/vertex_properties_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t ELEMENT_ADDED_CHANGES = 0xc;

constexpr std::uint32_t ELEMENT_KEPT_CHANGES = 9;

constexpr std::uint32_t ELEMENT_REBUILD_CHANGES = 1;

constexpr std::uint32_t ELEMENT_REMOVED_CHANGES = 0xd;

constexpr std::int32_t NO_TRACK = -1;

void add_trigger_marker(CustomTrack& track, double position) {
    engine::IntrusivePointer<TrackTriggerPoint> const point{new TrackTriggerPoint(position, TriggerType::none)};
    track.add_track_point(point.get());
}
}

AddElementCommand::AddElementCommand(Park* owner, std::int32_t coaster, std::int32_t target_track, bool keeps, ElementTrackData const* source,
                                         bool adds_trigger, NLCommand* trailing, double trigger_fraction)
    : ParkCommand(owner),
      trailing_command(engine::IntrusivePointer<NLCommand>::retained(trailing)),
      coaster_index(coaster),
      target_track_index(target_track),
      new_track_index(NO_TRACK),
      trigger_position_fraction(trigger_fraction),
      keeps_selection(keeps),
      adds_trigger_point(adds_trigger) {
    data.vertices = source->vertices;
    data.roll_points = source->roll_points;
    set_name("Add Element");
}

AddElementCommand::~AddElementCommand() = default;

bool AddElementCommand::execute(engine::JobState* job_state) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    new_track_index = track_count;
    coaster->add_custom_track(track_count);
    auto* const track = coaster->custom_track_at(new_track_index);
    track->flagged_for_rebuild = true;
    for (auto const& vertex : data.vertices) {
        track->add_vertex(static_cast<std::int32_t>(track->vertices.size()), {.x = vertex.position.x, .y = vertex.position.y, .z = vertex.position.z},
                          vertex.strict, vertex.position.w);
    }
    if (!keeps_selection) {
        auto const vertex_count = track->vertices.size();
        if ((vertex_count & 0xffffffffull) != 0) {
            auto* const last_vertex = track->vertex(static_cast<std::int32_t>(vertex_count) - 1);
            last_vertex->set_pick_selected(true, 0);
        }
    }
    auto const previous_step_only = coaster->step_point_pos_and_length_update_only;
    auto const previous_flagged_only = coaster->rebuilds_flagged_tracks_only;
    coaster->step_point_pos_and_length_update_only = 1;
    coaster->rebuilds_flagged_tracks_only = true;
    coaster->add_changes(ELEMENT_REBUILD_CHANGES);
    coaster->rebuild(nullptr);
    coaster->step_point_pos_and_length_update_only = previous_step_only;
    coaster->rebuilds_flagged_tracks_only = previous_flagged_only;
    track->flagged_for_rebuild = keeps_selection;
    auto const total_length = track->total_arc_length();
    data.apply_roll_points(*track);
    if (adds_trigger_point) {
        auto const coord = track->step_coord_from_arc_length(total_length * trigger_position_fraction);
        add_trigger_marker(*track, track->vertex_span_position_from_step_coord(coord));
    }
    if (target_track_index != NO_TRACK && !keeps_selection) {
        append_to_track(job_state, target_track_index, new_track_index);
        coaster->remove_custom_track(new_track_index);
        new_track_index = NO_TRACK;
    }
    if (keeps_selection) {
        auto const previous = coaster->rebuilds_flagged_tracks_only;
        coaster->rebuilds_flagged_tracks_only = true;
        coaster->add_changes(ELEMENT_KEPT_CHANGES);
        coaster->rebuilds_flagged_tracks_only = previous;
    } else {
        coaster->add_changes(ELEMENT_ADDED_CHANGES);
    }
    coaster_reference.reset();
    if (trailing_command != nullptr) {
        add_following(job_state, trailing_command.get());
    }
    return true;
}

void AddElementCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    if (new_track_index != NO_TRACK) {
        coaster->remove_custom_track(new_track_index);
    }
    coaster->add_changes(ELEMENT_REMOVED_CHANGES);
}

void AddElementCommand::append_to_track(engine::JobState* job_state, std::int32_t target_index, std::int32_t added_index) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const target = coaster->custom_track_at(target_index);
    auto* const added = coaster->custom_track_at(added_index);
    if ((target->vertices.size() & 0xffffffffull) != 0) {
        auto* const selection = new DeselectVertexCommand(park);
        selection->coaster_index = coaster_index;
        selection->custom_track_index = target_index;
        selection->vertex_index = static_cast<std::int32_t>(target->vertices.size()) - 1;
        auto const selection_reference = named_command(selection, "Selection change");
        add_following(job_state, selection);
    }
    added->build_intervals();
    added->compute_step_point_positions();
    added->compute_cumulative_arc_length();
    added->compute_parallel_transport();
    added->build_roll();
    engine::Vector2<double> const heartline_offset{};
    engine::Vector2<double> const third_trace_offset{};
    engine::Vector2<double> const fourth_trace_offset{};
    added->build_traces(true, true, true, heartline_offset, third_trace_offset, fourth_trace_offset);
    auto const target_vertex_count = target->vertices.size();
    auto const last_target_vertex = static_cast<std::int32_t>(target_vertex_count) - 1;
    auto const added_vertex_count = added->vertices.size();
    if (static_cast<std::int32_t>(added_vertex_count) >= 2) {
        auto const limit = static_cast<std::uint32_t>(added_vertex_count);
        for (std::uint32_t index = 1; index != limit; ++index) {
            auto* const vertex = added->vertex(static_cast<std::int32_t>(index));
            auto const selected = vertex->pick_selected(0);
            auto const vertex_reference =
                AddVertexCommand::create(park, coaster_index, target_index, static_cast<std::int32_t>(target_vertex_count + index - 1),
                                           &vertex->position, selected, false, vertex->strict, vertex->weight);
            add_following(job_state, vertex_reference.get());
        }
    }
    auto* const end_roll = added->end_roll_point.get();
    {
        auto* const created = new SetEndRollCommand(park);
        created->angle = end_roll->angle_in_degrees;
        created->previous_angle = 0.0;
        created->coaster_index = coaster_index;
        created->custom_track_index = target_index;
        created->vertical = end_roll->vertical;
        created->previous_vertical = false;
        created->strict = end_roll->strict;
        created->previous_strict = false;
        auto const end_roll_reference = named_command(created, "Set End-Roll");
        add_following(job_state, created);
    }
    auto* const start_roll = added->start_roll_point.get();
    {
        auto const start_roll_reference = AddRollPointCommand::create(park, coaster_index, target_index, static_cast<double>(last_target_vertex),
                                                                        start_roll->angle_in_degrees, start_roll->vertical, start_roll->strict, false, true);
        add_following(job_state, start_roll_reference.get());
    }
    auto const roll_point_count = added->roll_point_count(false, false);
    auto const target_vertex_offset = static_cast<double>(static_cast<std::int32_t>(target_vertex_count));
    if (roll_point_count >= 1) {
        for (std::int32_t index = 0; index != roll_point_count; ++index) {
            auto* const roll_point = added->roll_point(index, false, false);
            auto const position = (roll_point->vertex_span_position + target_vertex_offset) + -1.0;
            auto const roll_point_reference = AddRollPointCommand::create(park, coaster_index, target_index, position, roll_point->angle_in_degrees,
                                                                            roll_point->vertical, roll_point->strict, false, true);
            add_following(job_state, roll_point_reference.get());
        }
    }
    auto const trigger_point_count = added->track_trigger_point_count();
    if (trigger_point_count >= 1) {
        for (std::int32_t index = 0; index != trigger_point_count; ++index) {
            auto* const trigger_point = added->track_trigger_point(index);
            auto const position = (trigger_point->vertex_span_position + target_vertex_offset) + -1.0;
            auto const trigger_reference = AddTrackTriggerPointCommand::create(park, coaster_index, target_index, position, false,
                                                                                 trigger_point->trigger->name(), trigger_point->trigger_type);
            add_following(job_state, trigger_reference.get());
        }
    }
    if (static_cast<std::int32_t>(target_vertex_count) >= 1) {
        auto* const last_vertex = target->vertex(last_target_vertex);
        auto const properties_reference = VertexPropertiesCommand::create(park, coaster_index, target_index, last_target_vertex, last_vertex->position,
                                                                            1.0, last_vertex->locked, true);
        add_following(job_state, properties_reference.get());
    }
}

engine::IntrusivePointer<NLCommand> AddElementCommand::create(Park* park, std::int32_t coaster_index, std::int32_t target_track_index,
                                                              bool keeps_selection, ElementTrackData const* data, bool adds_trigger_point,
                                                              NLCommand* trailing_command, double trigger_position_fraction) {
    return engine::IntrusivePointer<NLCommand>{new AddElementCommand(park, coaster_index, target_track_index, keeps_selection, data, adds_trigger_point, trailing_command,
                                                    trigger_position_fraction)};
}
}
