#include "nolimits/commands/transform_coaster_command.hpp"

#include "engine/allege.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/change_plug_socket_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/pick_memento.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/transfer_table_special_track.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SUPPORTS_CHANGED = 0x4000;

constexpr auto MINIMUM_ROTATION = 0x1p-22;

template <typename Vector>
auto const& checked_element(Vector const& elements, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

template <typename Element>
Element* checked_element(std::vector<std::unique_ptr<Element>> const& elements, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index].get();
}

struct Transformation {
    TransformCoasterCommand* command;
    Park* park;
    bool translated;
    bool mirrored;
    bool rotated;
    CoasterTransformType type;
    engine::Matrix4x3rm<double> mirror_matrix;
    engine::Matrix4x3rm<double> rotation_matrix;
    std::uint32_t changes;

    void remember_moved(void* owner, std::uint64_t sub_index, std::int64_t pick_index) {
        auto memento = as_pick_object(owner)->create_pick_memento(sub_index, pick_index);
        if (memento.get() != nullptr) {
            command->mementos.push_back(std::move(memento));
        }
    }

    engine::IntrusivePointer<engine::RefObject> remember_retained(void* owner, std::uint64_t sub_index, std::int64_t pick_index) {
        auto memento = as_pick_object(owner)->create_pick_memento(sub_index, pick_index);
        if (memento.get() != nullptr) {
            command->mementos.push_back(memento);
        }
        return memento;
    }

    engine::Vector3<double> translated_position(engine::Vector3<double> position) const {
        if (translated) {
            position = {.x = command->translation.x + position.x,
                        .y = command->translation.y + position.y,
                        .z = command->translation.z + position.z};
        }
        return position;
    }

    engine::Vector3<double> mirrored_position(engine::Vector3<double> position) const {
        if (!mirrored) {
            return position;
        }
        if (type == CoasterTransformType::mirror_across_yz) {
            position.x = -position.x;
            return position;
        }
        position.z = -position.z;
        return position;
    }

    engine::Vector3<double> rotated_position(engine::Vector3<double> position) const {
        if (rotated) {
            return rotation_matrix.transform_point(position);
        }
        return position;
    }

    void transform_roll_point(CustomTrack* track, RollPoint* roll_point) {
        auto const position = roll_point->vertex_span_position_on_track(track);
        auto const coord = track->step_coord_from_vertex_span_position(position);
        engine::Matrix4x3rm<double> frame;
        track->matrix_at(TrackTrace::heartline, coord, true, frame);
        if (mirrored) {
            frame = mirror_matrix * frame;
        }
        if (rotated) {
            frame = rotation_matrix * frame;
        }
        auto const roll = roll_angle(frame, roll_point->vertical ? VerticalTolerance::degrees_75 : VerticalTolerance::degrees_15);
        roll_point->vertical = roll.vertical;
        roll_point->angle_in_degrees = roll.angle * 57.29577951308232;
    }

    void transform_roll_points(CustomTrack* track, std::int32_t roll_count) {
        auto const only_mirrored = mirrored && !rotated;
        auto const only_rotated = !mirrored && rotated;
        for (std::int32_t index = 0; index != roll_count; ++index) {
            auto* const roll_point = track->roll_point(index, true, true);
            remember_moved(roll_point, 0, park->find_pick_object_index(roll_point));
            if (only_mirrored && !roll_point->vertical) {
                roll_point->angle_in_degrees = -roll_point->angle_in_degrees;
                continue;
            }
            if (only_rotated && !roll_point->vertical) {
                continue;
            }
            transform_roll_point(track, roll_point);
        }
        changes |= 0x8u;
    }

    void transform_vertices(CustomTrack* track, std::int32_t vertex_total) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(vertex_total); ++index) {
            auto* const vertex = checked_vertex(track->vertices, index);
            remember_moved(vertex, 0, park->find_pick_object_index(vertex));
            auto position = translated_position(vertex->position);
            position = mirrored_position(position);
            position = rotated_position(position);
            clamp_to_park_bounds(position);
            vertex->position = position;
        }
        changes |= 0x1u;
    }

    void transform_custom_tracks(NLCoaster* coaster, std::int32_t track_total) {
        for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(track_total); ++track_index) {
            auto* const track = checked_element(coaster->custom_tracks, track_index).get();
            auto const roll_count = track->roll_point_count(true, true);
            if (roll_count >= 1) {
                if (rotated || mirrored) {
                    transform_roll_points(track, roll_count);
                } else {
                    for (std::int32_t index = 0; index != roll_count; ++index) {
                        track->roll_point(index, true, true);
                    }
                }
            }
            auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
            if (vertex_total >= 1) {
                transform_vertices(track, vertex_total);
            }
        }
    }

    void transform_special_tracks(NLCoaster* coaster, std::int32_t special_total) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(special_total); ++index) {
            auto* const special_track = checked_element(coaster->special_tracks, index);
            auto* const pick_object = special_track->pick_object.get();
            remember_moved(pick_object, 0, park->find_pick_object_index(pick_object));
            auto position = special_track->placement_position;
            auto rotation = special_track->placement_rotation;
            position = translated_position(position);
            if (mirrored) {
                if (type == CoasterTransformType::mirror_across_yz) {
                    rotation.y = -rotation.y;
                    position.x = -position.x;
                } else {
                    rotation.y = engine::radians(180.0) - rotation.y;
                    position.z = -position.z;
                }
            }
            if (rotated) {
                position = rotation_matrix.transform_point(position);
                rotation.y = command->pivot_and_rotation.y + rotation.y;
            }
            clamp_to_park_bounds(position);
            special_track->set_placement(position, rotation);
        }
        changes |= 0x2u;
    }

    void transform_footer_nodes(Supports* supports, std::int32_t footer_total) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(footer_total); ++index) {
            auto* const footer = checked_element(supports->footer_nodes, index);
            auto* const owner = supports->footer_nodes_pick_object.get();
            auto const memento = remember_retained(owner, index, park->find_pick_object_index(owner));
            engine::Vector3<double> position = {.x = static_cast<double>(footer->footer_position.x),
                                              .y = static_cast<double>(footer->footer_position.y),
                                              .z = static_cast<double>(footer->footer_position.z)};
            auto rotation = footer->rotation;
            position = translated_position(position);
            if (mirrored) {
                rotation = -rotation;
                if (type == CoasterTransformType::mirror_across_yz) {
                    position.x = -position.x;
                } else {
                    rotation = static_cast<float>(static_cast<double>(rotation) + engine::radians(180.0));
                    position.z = -position.z;
                }
            }
            if (rotated) {
                position = rotation_matrix.transform_point(position);
                rotation = static_cast<float>(static_cast<double>(rotation) - command->pivot_and_rotation.y);
            }
            footer->set_rotation(rotation);
            clamp_to_park_bounds(position);
            footer->set_position({.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)});
            changes |= SUPPORTS_CHANGED;
        }
    }

    void transform_beams(Supports* supports, std::int32_t beam_total) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(beam_total); ++index) {
            auto* const beam = checked_element(supports->beams, index);
            auto flags = beam->flags;
            if (!roll_mode_is_absolute(&flags)) {
                continue;
            }
            auto* const owner = supports->beams_pick_object.get();
            auto const memento = remember_retained(owner, index, park->find_pick_object_index(owner));
            auto roll = beam->roll;
            if (rotated) {
                roll = static_cast<float>(static_cast<double>(roll) - command->pivot_and_rotation.y);
            }
            auto const negated = -roll;
            beam->set_roll(type == CoasterTransformType::none ? roll : negated);
            changes |= SUPPORTS_CHANGED;
        }
    }

    void transform_free_nodes(Supports* supports, std::uint32_t free_node_count) {
        auto* const owner = supports->free_nodes_pick_object.get();
        auto const pick_index = park->find_pick_object_index(owner);
        if (static_cast<std::int32_t>(free_node_count) < 1) {
            return;
        }
        for (std::uint64_t index = 0; index != free_node_count; ++index) {
            auto* const node = checked_element(supports->free_nodes, index);
            auto const memento = remember_retained(supports->free_nodes_pick_object.get(), index, pick_index);
            engine::Vector3<double> position = {.x = static_cast<double>(node->free_position.x),
                                              .y = static_cast<double>(node->free_position.y),
                                              .z = static_cast<double>(node->free_position.z)};
            position = translated_position(position);
            position = mirrored_position(position);
            position = rotated_position(position);
            clamp_to_park_bounds(position);
            node->set_position({.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)});
            changes |= SUPPORTS_CHANGED;
        }
    }
};
}

TransformCoasterCommand::TransformCoasterCommand(Park* owner, std::int32_t index, engine::Vector3<double> const* new_translation,
                                                     engine::Vector3<double> const* new_pivot_and_rotation, CoasterTransformType new_type)
    : ParkCommand(owner), translation(*new_translation), pivot_and_rotation(*new_pivot_and_rotation), coaster_index(index), type(new_type) {
    set_name("Transform Coaster");
}

TransformCoasterCommand::~TransformCoasterCommand() = default;

std::uint32_t TransformCoasterCommand::mirror_transfer_connections(engine::JobState* job_state, NLCoaster* coaster) {
    std::uint32_t changes = 0;
    auto const special_total = static_cast<std::int32_t>(coaster->special_tracks.size());
    for (std::int32_t special_index = 0; special_index < special_total; ++special_index) {
        auto const* const transfer_table = coaster->special_track_at_index(special_index)->as_transfer_table_special_track();
        if (transfer_table == nullptr || transfer_table->transfer_mode != SpecialTrackType::transfer_table) {
            continue;
        }
        for (auto const plug : {true, false}) {
            auto const count = static_cast<std::int32_t>(plug ? transfer_table->next_connections.size() : transfer_table->previous_connections.size());
            if (count < 2) {
                continue;
            }
            for (std::int32_t index = 0; index < count / 2; ++index) {
                auto command = engine::IntrusivePointer<NLCommand>{new ChangePlugSocketCommand(park, coaster_index, special_index, index, count - 1 - index, plug)};
                add_preceding(job_state, command.get());
            }
            changes |= 0x10u;
        }
    }
    return changes;
}

bool TransformCoasterCommand::execute(engine::JobState* job_state) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto const translated = !(translation.x == 0.0 && translation.y == 0.0 && translation.z == 0.0);
    auto const mirrored = type != CoasterTransformType::none;
    auto const angle = std::fabs(pivot_and_rotation.y);
    if (!translated && !mirrored && !(angle >= MINIMUM_ROTATION)) {
        return false;
    }
    Transformation transformation = {.command = this,
                                     .park = park,
                                     .translated = translated,
                                     .mirrored = mirrored,
                                     .rotated = angle >= MINIMUM_ROTATION,
                                     .type = type,
                                     .mirror_matrix = engine::Matrix4x3rm<double>::identity(),
                                     .rotation_matrix = engine::Matrix4x3rm<double>::identity(),
                                     .changes = 0};
    if (transformation.rotated) {
        transformation.rotation_matrix.translate_locally(pivot_and_rotation.x, 0.0, pivot_and_rotation.z);
        transformation.rotation_matrix.rotate_locally_around_y(pivot_and_rotation.y);
        transformation.rotation_matrix.translate_locally(-pivot_and_rotation.x, 0.0, -pivot_and_rotation.z);
    }
    if (mirrored) {
        auto const first_scale = type == CoasterTransformType::mirror_across_xy ? 1.0 : -1.0;
        auto const last_scale = type == CoasterTransformType::mirror_across_xy ? -1.0 : 1.0;
        transformation.mirror_matrix = {.rows = {{{first_scale, 0.0, 0.0, 0.0}, {0.0, 1.0, 0.0, 0.0}, {0.0, 0.0, last_scale, 0.0}}}};
    }
    mementos.clear();
    if (mirrored) {
        transformation.changes |= mirror_transfer_connections(job_state, coaster);
    }
    auto const track_total = static_cast<std::int32_t>(coaster->custom_tracks.size());
    if (track_total >= 1) {
        transformation.transform_custom_tracks(coaster, track_total);
    }
    auto const special_total = static_cast<std::int32_t>(coaster->special_tracks.size());
    if (special_total >= 1) {
        transformation.transform_special_tracks(coaster, special_total);
    }
    auto* const supports = coaster->supports.get();
    auto const footer_total = static_cast<std::int32_t>(supports->footer_nodes.size());
    if (footer_total >= 1) {
        transformation.transform_footer_nodes(supports, footer_total);
    }
    if (transformation.rotated || mirrored) {
        auto const beam_total = static_cast<std::int32_t>(supports->beams.size());
        if (beam_total >= 1) {
            transformation.transform_beams(supports, beam_total);
        }
    }
    auto const free_node_count = static_cast<std::uint32_t>(supports->free_nodes.size());
    if (free_node_count != 0) {
        transformation.transform_free_nodes(supports, free_node_count);
    }
    coaster->add_changes(transformation.changes);
    return transformation.changes != 0;
}

void TransformCoasterCommand::undo(engine::JobState*) {
    if (mementos.size() != 0) {
        for (auto index = mementos.size() - 1; index != static_cast<std::size_t>(-1); --index) {
            auto* const memento = mementos[index].get();
            if (memento == nullptr) {
                continue;
            }
            auto* const target = park->pick_object_at_index(as_memento(memento)->pick_argument);
            ASSERT(target != nullptr);
            as_pick_object(target)->restore_pick_memento(memento);
        }
    }
    mementos.clear();
}

engine::IntrusivePointer<NLCommand> TransformCoasterCommand::create(Park* park, std::int32_t coaster_index, engine::Vector3<double> const* translation,
                                                                    engine::Vector3<double> const* pivot_and_rotation, CoasterTransformType type) {
    return engine::IntrusivePointer<NLCommand>{new TransformCoasterCommand(park, coaster_index, translation, pivot_and_rotation, type)};
}
}
