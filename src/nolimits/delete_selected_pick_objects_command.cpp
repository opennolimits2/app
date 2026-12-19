#include "nolimits/commands/delete_selected_pick_objects_command.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/delete_plug_connection_command.hpp"
#include "nolimits/commands/delete_socket_connection_command.hpp"
#include "nolimits/commands/delete_track_point_sub_command.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/delete_selected_pick_objects_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/support.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {

constexpr auto ONE_HALF = 0.5;
constexpr auto MINIMUM_LENGTH = 0x1p-22;

double vertex_neighbor_ratio(CustomTrack const& track, NLVertex const* vertex, std::int32_t vertex_index, std::int32_t position_after,
                             std::int32_t current_count) {
    auto const before = position_after - 2;
    std::int32_t previous_index = 0;
    std::int32_t next_index = 0;
    if (before >= 0 && position_after < current_count) {
        previous_index = before;
        next_index = position_after;
    } else {
        if (current_count <= 2) {
            return ONE_HALF;
        }
        if (!track.closed_circuit) {
            return ONE_HALF;
        }
        previous_index = vertex_index == 0 ? current_count - 1 : before;
        next_index = position_after == current_count ? 0 : position_after;
    }
    if (previous_index == -1 || next_index == -1) {
        return ONE_HALF;
    }
    auto const& previous = track.vertex(previous_index)->position;
    auto const& current = vertex->position;
    auto const& next = track.vertex(next_index)->position;
    auto const previous_x = previous.x - current.x;
    auto const previous_y = previous.y - current.y;
    auto const previous_z = previous.z - current.z;
    auto const previous_length = std::sqrt(previous_x * previous_x + previous_y * previous_y + previous_z * previous_z);
    auto const next_x = current.x - next.x;
    auto const next_y = current.y - next.y;
    auto const next_z = current.z - next.z;
    auto const next_length = std::sqrt(next_x * next_x + next_y * next_y + next_z * next_z);
    auto const clamped_previous = engine::propagating_maximum(previous_length, MINIMUM_LENGTH);
    auto const clamped_next = engine::propagating_maximum(next_length, MINIMUM_LENGTH);
    return clamped_previous / (clamped_previous + clamped_next);
}

}

enum class VertexOutcome {
    next_vertex,
    track_deleted,
};

template <typename Primitive, typename... Arguments>
bool DeleteSelectedPickObjectsCommand::add_created(engine::JobState* job_state, Arguments... arguments) {
    auto* const created = new Primitive(arguments...);
    engine::IntrusivePointer<NLCommand> const holder{created};
    return add_following(job_state, created);
}

template <typename Element>
Element* DeleteSelectedPickObjectsCommand::checked_support(std::vector<std::unique_ptr<Element>> const& elements, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index].get();
}

VertexOutcome DeleteSelectedPickObjectsCommand::remove_vertex_with_dependents(engine::JobState* job_state, NLCoaster& coaster, std::int32_t coaster_index,
                                                                                std::int32_t track_index, CustomTrack& track, std::int32_t vertex_index,
                                                                                bool& changed) {
    auto* const park = this->park;
    auto& base_track = track;
    auto const position_after = vertex_index + 1;
    auto* const vertex = track.vertex(vertex_index);
    auto const vertices_before = track.vertices.size();
    vertex->set_pick_selected(false, 0);
    auto const vertices_now = static_cast<std::int32_t>(track.vertices.size());
    auto const ratio = vertex_neighbor_ratio(track, vertex, vertex_index, position_after, vertices_now);
    auto working = add_created<DeleteVertexPrimitive>(job_state, park, coaster_index, track_index, vertex_index) || changed;
    auto const old_vertex_count = static_cast<std::int32_t>(vertices_before);
    auto const was_last = position_after == old_vertex_count;
    auto const vertices_after = static_cast<std::int32_t>(track.vertices.size());
    auto last = was_last;
    bool first_handled = false;
    bool last_handled = false;
    auto const create_plug = [&] {
        auto const special_index = coaster.special_track_index(track.previous_special_track);
        if (special_index != -1) {
            auto const connection_index = track.previous_connection_index;
            working = add_created<DeletePlugConnectionCommand>(job_state, park, coaster_index, special_index, connection_index) || working;
        }
        first_handled = true;
    };
    auto const create_socket = [&] {
        auto const special_index = coaster.special_track_index(track.next_special_track);
        if (special_index != -1) {
            auto const connection_index = track.next_connection_index;
            working = add_created<DeleteSocketConnectionCommand>(job_state, park, coaster_index, special_index, connection_index) || working;
        }
        last_handled = true;
    };
    auto const plug_branch = [&] {
        create_plug();
        if (last) {
            create_socket();
        } else {
            last_handled = false;
        }
    };
    auto const socket_branch = [&] {
        first_handled = false;
        if (last) {
            create_socket();
        } else {
            last_handled = false;
        }
    };
    auto const common_branch = [&] {
        if (vertex_index == 0) {
            plug_branch();
        } else {
            socket_branch();
        }
    };
    if (base_track.closed_circuit) {
        if (vertices_after <= 3) {
            working = add_created<DisconnectClosedCircuitPrimitive>(job_state, park, coaster_index, track_index) || working;
        }
        common_branch();
    } else {
        auto const* const next_special = track.next_special_track;
        auto const* const previous_special = track.previous_special_track;
        if (next_special == nullptr) {
            if (vertices_after < 2 && previous_special != nullptr) {
                plug_branch();
            } else if (vertex_index != 0) {
                socket_branch();
            } else {
                plug_branch();
            }
        } else if (previous_special == nullptr) {
            last = vertices_after < 2 || was_last;
            if (vertex_index != 0) {
                socket_branch();
            } else {
                plug_branch();
            }
        } else if (vertices_after > 3) {
            common_branch();
        } else {
            last = true;
            if (vertices_after < 2 || vertex_index == 0) {
                plug_branch();
            } else {
                first_handled = false;
                create_socket();
            }
        }
    }
    auto const point_count = static_cast<std::int32_t>(base_track.track_points.size());
    if (point_count >= 1) {
        auto const last_vertex_position = static_cast<double>(old_vertex_count - 1);
        auto const second_last_vertex_position = static_cast<double>(old_vertex_count - 2);
        auto const position_after_value = static_cast<double>(position_after);
        auto const complement = 1.0 - ratio;
        auto const vertex_index_value = static_cast<double>(vertex_index);
        auto const previous_index_value = static_cast<double>(position_after - 2);
        auto const move_point = [&](std::int32_t track_point_index, double new_position, double previous_position) {
            working = add_created<MoveTrackPointPrimitive>(job_state, park, coaster_index, track_index, track_point_index, new_position,
                                                           previous_position) ||
                      working;
        };
        auto const delete_point = [&](TrackPoint* point) {
            working = add_created<DeleteTrackPointSubCommand>(job_state, park, point) || working;
        };
        auto const move_middle = [&](TrackPoint* point, std::int32_t track_point_index) {
            auto const span = point->vertex_span_position;
            if (span >= position_after_value) {
                move_point(track_point_index, span + -1.0, span);
            } else if (span >= vertex_index_value) {
                move_point(track_point_index, (span - vertex_index_value) * complement + ratio + previous_index_value,
                           span);
            } else if (span > previous_index_value) {
                move_point(track_point_index, interpolated_span_position(span, previous_index_value, ratio, previous_index_value), span);
            }
        };
        for (std::int32_t track_point_index = point_count - 1; track_point_index >= 0; --track_point_index) {
            auto* const point = base_track.track_point(track_point_index);
            if (vertex_index == 0 && !base_track.closed_circuit) {
                auto const span = point->vertex_span_position;
                if (span < 1.0) {
                    delete_point(point);
                } else {
                    move_point(track_point_index, span + -1.0, span);
                }
                continue;
            }
            if (position_after == old_vertex_count && !base_track.closed_circuit) {
                auto const span = point->vertex_span_position;
                if (span > previous_index_value) {
                    delete_point(point);
                }
                continue;
            }
            if (vertex_index == 0 && base_track.closed_circuit) {
                auto const span = point->vertex_span_position;
                if (span >= last_vertex_position) {
                    move_point(track_point_index, interpolated_span_position(span, last_vertex_position, ratio, second_last_vertex_position), span);
                } else if (span >= 1.0) {
                    move_point(track_point_index, span + -1.0, span);
                } else if (span >= 0.0) {
                    move_point(track_point_index, span * complement + ratio + second_last_vertex_position, span);
                }
                continue;
            }
            move_middle(point, track_point_index);
        }
        auto const second_count = static_cast<std::int32_t>(base_track.track_points.size());
        if (second_count >= 1) {
            for (std::int32_t track_point_index = second_count - 1; track_point_index >= 0; --track_point_index) {
                auto* const point = base_track.track_point(track_point_index);
                auto const span = point->vertex_span_position;
                if (base_track.closed_circuit) {
                    if (!(span < 0.0)) {
                        continue;
                    }
                    auto const size = static_cast<std::int32_t>(track.vertices.size());
                    if (!(span > static_cast<double>(size))) {
                        continue;
                    }
                } else {
                    if (!(span < 0.0)) {
                        continue;
                    }
                    auto const size = static_cast<std::int32_t>(track.vertices.size());
                    if (!(span > static_cast<double>(size - 1))) {
                        continue;
                    }
                }
                delete_point(point);
            }
        }
    }
    auto const delete_track = [&] {
        auto remaining = static_cast<std::int32_t>(base_track.track_points.size()) - 1;
        while (remaining >= 0) {
            auto* const point = base_track.track_point(remaining);
            working = add_created<DeleteTrackPointSubCommand>(job_state, park, point) || working;
            --remaining;
        }
        changed = add_created<DeleteCustomTrackPrimitive>(job_state, park, coaster_index, track_index) || working;
        return VertexOutcome::track_deleted;
    };
    if (vertices_after == 1) {
        if (!(first_handled || last_handled) || track.previous_special_track != nullptr || track.next_special_track != nullptr) {
            changed = working;
            return VertexOutcome::next_vertex;
        }
        working = add_created<DeleteVertexPrimitive>(job_state, park, coaster_index, track_index, 0) || working;
        return delete_track();
    }
    if (vertices_after == 0) {
        return delete_track();
    }
    changed = working;
    return VertexOutcome::next_vertex;
}

DeleteSelectedPickObjectsCommand::DeleteSelectedPickObjectsCommand(Park* owner, std::int32_t const* layer_mask) : ParkCommand(owner) {
    set_name("Delete");
    auto const& scene_instances = park->scene_object_instances;
    auto const scene_count = scene_instances.size();
    if (static_cast<std::int32_t>(scene_count) >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(scene_count); ++index) {
            auto const& instances = park->scene_object_instances;
            ASSERT_VECTOR_INDEX(index, instances.size());
            auto* const instance = instances[index].get();
            auto const flags = instance->modification_flags();
            if ((*layer_mask & flags.flags) == 0) {
                continue;
            }
            if (instance->pick_selected(0) == 0) {
                continue;
            }
            add_entry(DeletionTarget::scene_object_instance, static_cast<std::int32_t>(index), -1, -1);
        }
    }
    auto const coaster_count = park->coasters.size();
    for (std::int32_t coaster_index = 0; static_cast<std::int32_t>(coaster_count) >= 1 && coaster_index != static_cast<std::int32_t>(coaster_count);
         ++coaster_index) {
        auto const coaster = park->retain_coaster(coaster_index);
        auto const custom_track_count = coaster->custom_tracks.size();
        if (static_cast<std::int32_t>(custom_track_count) >= 1) {
            for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(custom_track_count); ++track_index) {
                auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
                auto const point_count = track->track_points.size();
                if (static_cast<std::int32_t>(point_count) >= 1) {
                    for (std::int32_t point_index = 0; point_index != static_cast<std::int32_t>(point_count); ++point_index) {
                        auto* const point = track->track_point(point_index);
                        if (point->pick_selected(0) == 0) {
                            continue;
                        }
                        auto const flags = point->modification_flags();
                        if ((*layer_mask & flags.flags) == 0) {
                            continue;
                        }
                        add_entry(DeletionTarget::track_point, coaster_index, static_cast<std::int32_t>(track_index), point_index);
                    }
                }
                auto const vertex_count = track->vertices.size();
                if (static_cast<std::int32_t>(vertex_count) >= 1) {
                    for (std::uint64_t vertex_index = 0; vertex_index != static_cast<std::uint32_t>(vertex_count); ++vertex_index) {
                        auto* const vertex = track->vertex(static_cast<std::int32_t>(vertex_index));
                        if (vertex->pick_selected(0) == 0) {
                            continue;
                        }
                        auto const flags = vertex->modification_flags();
                        if ((*layer_mask & flags.flags) == 0) {
                            continue;
                        }
                        add_entry(DeletionTarget::vertex, coaster_index, static_cast<std::int32_t>(track_index),
                                  static_cast<std::int32_t>(vertex_index));
                    }
                }
            }
        }
        auto const special_count = coaster->special_tracks.size();
        if (static_cast<std::int32_t>(special_count) >= 1) {
            for (auto special_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(special_count)) - 1; special_index >= 0; --special_index) {
                auto* const special_track = coaster->special_track_at_index(special_index);
                auto* const pick_object = special_track->pick_object.get();
                if (pick_object->pick_selected(0) == 0) {
                    continue;
                }
                auto const flags = pick_object->modification_flags();
                if ((*layer_mask & flags.flags) == 0) {
                    continue;
                }
                add_entry(DeletionTarget::special_track, coaster_index, special_index, -1);
            }
        }
        auto* const supports = coaster->supports.get();
        if ((*layer_mask & supports->beams_pick_object->modification_flags().flags) != 0) {
            auto const beam_count = supports->beams.size();
            if (static_cast<std::int32_t>(beam_count) >= 1) {
                for (std::uint64_t beam_index = 0; beam_index != static_cast<std::uint32_t>(beam_count); ++beam_index) {
                    auto* const beam = checked_support(supports->beams, beam_index);
                    if (beam->selected) {
                        add_entry(DeletionTarget::beam, coaster_index, static_cast<std::int32_t>(beam_index), -1);
                    }
                    auto const node_count = beam->beam_nodes.size();
                    if (static_cast<std::int32_t>(node_count) >= 1) {
                        for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(node_count); ++node_index) {
                            ASSERT_VECTOR_INDEX(node_index, beam->beam_nodes.size());
                            if (beam->beam_nodes[node_index]->selected) {
                                add_entry(DeletionTarget::beam_node, coaster_index, static_cast<std::int32_t>(beam_index),
                                          static_cast<std::int32_t>(node_index));
                            }
                        }
                    }
                }
            }
        }
        if ((*layer_mask & supports->free_nodes_pick_object->modification_flags().flags) != 0) {
            auto const free_count = supports->free_nodes.size();
            if (static_cast<std::int32_t>(free_count) >= 1) {
                for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(free_count); ++node_index) {
                    if (checked_support(supports->free_nodes, node_index)->selected) {
                        add_entry(DeletionTarget::free_node, coaster_index, static_cast<std::int32_t>(node_index), -1);
                    }
                }
            }
        }
        if ((*layer_mask & supports->footer_nodes_pick_object->modification_flags().flags) != 0) {
            auto const footer_count = supports->footer_nodes.size();
            if (static_cast<std::int32_t>(footer_count) >= 1) {
                for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(footer_count); ++node_index) {
                    if (checked_support(supports->footer_nodes, node_index)->selected) {
                        add_entry(DeletionTarget::footer_node, coaster_index, static_cast<std::int32_t>(node_index), -1);
                    }
                }
            }
        }
    }
}

bool DeleteSelectedPickObjectsCommand::execute(engine::JobState* job_state) {
    bool changed = false;
    auto const scene_count = static_cast<std::int32_t>(park->scene_object_instances.size());
    if (scene_count >= 1 && !entries.empty()) {
        for (std::int64_t position = scene_count; position >= 1; --position) {
            auto const index = position - 1;
            if (!contains_entry(entries, DeletionTarget::scene_object_instance, static_cast<std::int32_t>(index), -1, -1)) {
                continue;
            }
            auto const& instances = park->scene_object_instances;
            ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), instances.size());
            auto* const instance = instances[index].get();
            instance->set_pick_selected(false, 0);
            changed = add_created<DeleteSceneObjectInstancePrimitive>(job_state, park, instance, static_cast<std::int32_t>(index)) || changed;
        }
    }
    auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
    if (coaster_count < 1) {
        return changed;
    }
    for (std::int32_t coaster_index = 0; coaster_index != coaster_count; ++coaster_index) {
        auto const coaster = park->retain_coaster(coaster_index);
        auto* const supports = coaster->supports.get();
        std::vector<Support*> collected;
        auto const beam_count = supports->beams.size();
        if (static_cast<std::int32_t>(beam_count) >= 1) {
            for (std::uint64_t beam_index = 0; beam_index != static_cast<std::uint32_t>(beam_count); ++beam_index) {
                auto* const beam = checked_support(supports->beams, beam_index);
                if (contains_entry(entries, DeletionTarget::beam, coaster_index, static_cast<std::int32_t>(beam_index), -1)) {
                    collected.push_back(beam);
                }
                auto const node_count = beam->beam_nodes.size();
                if (static_cast<std::int32_t>(node_count) >= 1 && !entries.empty()) {
                    for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(node_count); ++node_index) {
                        if (!contains_entry(entries, DeletionTarget::beam_node, coaster_index, static_cast<std::int32_t>(beam_index),
                                            static_cast<std::int32_t>(node_index))) {
                            continue;
                        }
                        ASSERT_VECTOR_INDEX(node_index, beam->beam_nodes.size());
                        collected.push_back(beam->beam_nodes[node_index].get());
                    }
                }
            }
        }
        auto const free_count = supports->free_nodes.size();
        if (static_cast<std::int32_t>(free_count) >= 1 && !entries.empty()) {
            for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(free_count); ++node_index) {
                if (contains_entry(entries, DeletionTarget::free_node, coaster_index, static_cast<std::int32_t>(node_index), -1)) {
                    collected.push_back(checked_support(supports->free_nodes, node_index));
                }
            }
        }
        auto const footer_count = supports->footer_nodes.size();
        if (static_cast<std::int32_t>(footer_count) >= 1 && !entries.empty()) {
            for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(footer_count); ++node_index) {
                if (contains_entry(entries, DeletionTarget::footer_node, coaster_index, static_cast<std::int32_t>(node_index), -1)) {
                    collected.push_back(checked_support(supports->footer_nodes, node_index));
                }
            }
        }
        auto const supports_changed =
            delete_supports(job_state, coaster_index, supports, collected);
        changed = supports_changed || changed;
    }
    for (std::int32_t coaster_index = 0; coaster_index != static_cast<std::int32_t>(park->coasters.size()); ++coaster_index) {
        auto const coaster = park->retain_coaster(coaster_index);
        auto const custom_track_count = coaster->custom_tracks.size();
        if (static_cast<std::int32_t>(custom_track_count) < 1) {
            continue;
        }
        for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(custom_track_count); ++track_index) {
            auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
            auto const point_count = static_cast<std::int32_t>(track->track_points.size());
            if (point_count < 1 || entries.empty()) {
                continue;
            }
            for (std::int32_t track_point_index = point_count - 1; track_point_index >= 0; --track_point_index) {
                if (!contains_entry(entries, DeletionTarget::track_point, coaster_index, static_cast<std::int32_t>(track_index), track_point_index)) {
                    continue;
                }
                auto* const point = track->track_point(track_point_index);
                point->set_pick_selected(false, 0);
                changed = add_created<DeleteTrackPointSubCommand>(job_state, park, point) || changed;
            }
        }
    }
    for (std::int32_t coaster_index = 0; coaster_index != static_cast<std::int32_t>(park->coasters.size()); ++coaster_index) {
        auto const coaster = park->retain_coaster(coaster_index);
        auto const custom_track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
        for (std::int32_t track_index = custom_track_count - 1; track_index >= 0; --track_index) {
            auto* const track = coaster->custom_track_at(track_index);
            auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
            if (vertex_count < 1 || entries.empty()) {
                continue;
            }
            for (std::int32_t vertex_index = vertex_count - 1; vertex_index >= 0; --vertex_index) {
                if (!contains_entry(entries, DeletionTarget::vertex, coaster_index, track_index, vertex_index)) {
                    continue;
                }
                if (remove_vertex_with_dependents(job_state, *coaster.get(), coaster_index, track_index, *track, vertex_index, changed) ==
                    VertexOutcome::track_deleted) {
                    break;
                }
            }
        }
        auto const special_count = static_cast<std::int32_t>(coaster->special_tracks.size());
        if (special_count < 1 || entries.empty()) {
            continue;
        }
        for (std::int32_t special_index = special_count - 1; special_index >= 0; --special_index) {
            if (!contains_entry(entries, DeletionTarget::special_track, coaster_index, special_index, -1)) {
                continue;
            }
            auto* const special_track = coaster->special_track_at_index(special_index);
            special_track->pick_object->set_pick_selected(false, 0);
            auto const previous_count = static_cast<std::int32_t>(special_track->previous_connections.size());
            for (std::int32_t connection_index = previous_count - 1; connection_index >= 0; --connection_index) {
                if (checked_connection(special_track->previous_connections, connection_index).track == nullptr) {
                    continue;
                }
                changed = add_created<DeleteSocketConnectionCommand>(job_state, park, coaster_index, special_index, connection_index) ||
                          changed;
            }
            auto const next_count = static_cast<std::int32_t>(special_track->next_connections.size());
            for (std::int32_t connection_index = next_count - 1; connection_index >= 0; --connection_index) {
                if (checked_connection(special_track->next_connections, connection_index).track == nullptr) {
                    continue;
                }
                changed = add_created<DeletePlugConnectionCommand>(job_state, park, coaster_index, special_index, connection_index) ||
                          changed;
            }
            changed = add_created<DeleteSpecialTrackPrimitive>(job_state, park, coaster_index, special_index) || changed;
        }
    }
    return changed;
}
}
