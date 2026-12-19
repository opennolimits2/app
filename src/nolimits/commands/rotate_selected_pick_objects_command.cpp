#include "nolimits/commands/rotate_selected_pick_objects_command.hpp"

#include "engine/allege.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/lambda_pick_object_iterator.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_memento.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_vertex.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto ALIGNED_TOLERANCE = 0.001;
}

struct TrackVertexIndices {
    CustomTrack const* track = nullptr;
    std::vector<std::int32_t> indices;
};

bool RotateSelectedPickObjectsCommand::collect_vertex(std::vector<TrackVertexIndices>* tracks, void* object, std::int64_t index) {
    auto* const pick_object = as_pick_object(object);
    if (!pick_object->pick_selected(0)) {
        return true;
    }
    auto const flags = pick_object->modification_flags();
    if ((layer_mask & flags.flags) == 0) {
        return true;
    }
    auto* const vertex = dynamic_cast<NLVertex*>(static_cast<PickObject*>(object));
    if (vertex == nullptr || vertex->locked) {
        return true;
    }
    auto created = pick_object->create_pick_memento(0, static_cast<std::uint64_t>(index));
    if (created.get() == nullptr) {
        return true;
    }
    undo_mementos.push_back(created);
    auto const* const owner = vertex->owner_track;
    auto const& vertices = owner->vertices;
    if (static_cast<std::int32_t>(vertices.size()) < 1) {
        return true;
    }
    std::uint64_t vertex_position = 0;
    for (;;) {
        ASSERT(vertices.size() != vertex_position);
        if (vertices[vertex_position].get() == vertex) {
            break;
        }
        ++vertex_position;
        if (static_cast<std::uint32_t>(vertices.size()) == vertex_position) {
            return true;
        }
    }
    auto const vertex_index = static_cast<std::int32_t>(vertex_position);
    for (auto& entry : *tracks) {
        if (entry.track == owner) {
            entry.indices.push_back(vertex_index);
            return true;
        }
    }
    tracks->push_back({.track = owner, .indices = {vertex_index}});
    return true;
}

bool RotateSelectedPickObjectsCommand::collect_roll_point(std::vector<TrackVertexIndices>* tracks, void* object, std::int64_t index) {
    if (object == nullptr) {
        return true;
    }
    auto* const pick_object = as_pick_object(object);
    if (pick_object->as_track_point() == nullptr) {
        return true;
    }
    auto* const roll_point = pick_object->as_track_point()->as_roll_point();
    if (roll_point == nullptr) {
        return true;
    }
    auto* const base_track = roll_point->base_track;
    auto entry = tracks->begin();
    for (;; ++entry) {
        if (entry == tracks->end()) {
            return true;
        }
        auto const* const recorded = entry->track;
        if (recorded == base_track->as_custom_track()) {
            break;
        }
    }
    auto const last_vertex = [&] {
        return static_cast<std::int32_t>(entry->track->vertices.size() - 1);
    };
    double position = 0;
    if (!roll_point->is_track_start) {
        position = roll_point->is_track_end ? static_cast<double>(last_vertex()) : roll_point->vertex_span_position;
    }
    auto const span = static_cast<float>(position);
    auto const upper = static_cast<float>(last_vertex());
    auto const limited = span < upper ? span : upper;
    auto const clamped = span > 0.0f ? limited : 0.0f;
    if (entry->indices.empty()) {
        return true;
    }
    auto const rounded_position = static_cast<double>(clamped);
    auto const lower = static_cast<std::int32_t>(std::ceil(rounded_position));
    auto const upper_index = lower + 1;
    bool has_lower = false;
    bool has_upper = false;
    for (auto const candidate : entry->indices) {
        has_lower = has_lower || candidate == lower;
        has_upper = has_upper || candidate == upper_index;
    }
    if (!has_lower || !has_upper) {
        auto const fraction = static_cast<float>(rounded_position - static_cast<double>(lower));
        if (fraction != 0.0f || !has_lower) {
            return true;
        }
    }
    auto created = pick_object->create_pick_memento(0, static_cast<std::uint64_t>(index));
    if (created.get() != nullptr) {
        undo_mementos.push_back(created);
    }
    auto const* const custom_track = base_track->as_custom_track();
    StepCoord coord;
    if (roll_point->is_track_start) {
        coord = {};
    } else if (roll_point->is_track_end) {
        coord = custom_track->upper_step_coord();
    } else {
        coord = custom_track->step_coord_from_vertex_span_position(roll_point->vertex_span_position);
    }
    RotatePickFrame picked;
    custom_track->matrix_at(TrackTrace::heartline, coord, true, picked.frame);
    picked.pick_object = roll_point;
    frames.emplace_back(picked);
    return true;
}

bool RotateSelectedPickObjectsCommand::collect_special_track(void* object, std::int64_t index) {
    auto* const pick_object = as_pick_object(object);
    if (!pick_object->pick_selected(0)) {
        return true;
    }
    auto const flags = pick_object->modification_flags();
    if ((layer_mask & flags.flags) == 0) {
        return true;
    }
    if (dynamic_cast<SpecialTrackPickObject*>(static_cast<PickObject*>(object)) == nullptr) {
        return true;
    }
    auto created = pick_object->create_pick_memento(0, static_cast<std::uint64_t>(index));
    if (created.get() == nullptr) {
        return true;
    }
    undo_mementos.push_back(std::move(created));
    return true;
}

bool RotateSelectedPickObjectsCommand::collect_other(void* object, std::int64_t index) {
    auto* const pick_object = as_pick_object(object);
    auto const flags = pick_object->modification_flags();
    if ((layer_mask & flags.flags) == 0) {
        return true;
    }
    if (dynamic_cast<RollPoint*>(static_cast<PickObject*>(object)) != nullptr ||
        dynamic_cast<NLVertex*>(static_cast<PickObject*>(object)) != nullptr ||
        dynamic_cast<SpecialTrackPickObject*>(static_cast<PickObject*>(object)) != nullptr) {
        return true;
    }
    if (pick_object->as_track_point() != nullptr) {
        return true;
    }
    auto const count = pick_object->pick_count();
    for (std::uint64_t pick = 0; pick != count; ++pick) {
        if (!pick_object->pick_selected(static_cast<std::int64_t>(pick))) {
            continue;
        }
        if (!pick_object->supports_move_type(PickMoveType::translate_free, pick) &&
            !pick_object->supports_move_type(PickMoveType::rotate_free, pick) && !(axis_aligned && pick_object->supports_move_type(PickMoveType::rotate_y, pick))) {
            continue;
        }
        auto created = pick_object->create_pick_memento(pick, static_cast<std::uint64_t>(index));
        if (created.get() != nullptr) {
            undo_mementos.push_back(std::move(created));
        }
    }
    return true;
}

RotateSelectedPickObjectsCommand::RotateSelectedPickObjectsCommand(Park* owner, engine::Vector3<double> const* new_axis,
                                                                       engine::Vector3<double> const* new_pivot, std::int32_t const* new_layer_mask)
    : ExtendedModifyParkCommand(owner), axis(*new_axis), pivot(*new_pivot), layer_mask(*new_layer_mask), first_execution(true) {
    axis = engine::normalized(axis);
    if (std::fabs(axis.x) <= ALIGNED_TOLERANCE && std::fabs(axis.y) >= 0.999) {
        auto const flat = std::fabs(axis.z) <= ALIGNED_TOLERANCE;
        axis_aligned = flat;
        if (flat) {
            axis.x = 0;
            axis.y = axis.y > 0.0 ? 1.0 : -1.0;
            axis.z = 0;
        }
    } else {
        axis_aligned = false;
    }
    set_name("Rotate");
}

RotateSelectedPickObjectsCommand::~RotateSelectedPickObjectsCommand() = default;

bool RotateSelectedPickObjectsCommand::execute(engine::JobState*) {
    if (first_execution) {
        first_execution = false;
        return !undo_mementos.empty();
    }
    bool changed = false;
    for (auto const& entry : redo_mementos) {
        auto* const memento = entry.get();
        auto* const pick_object = park->pick_object_at_index(as_memento(memento)->pick_argument);
        ASSERT(pick_object != nullptr);
        changed = as_pick_object(pick_object)->restore_pick_memento(memento) | changed;
    }
    return changed;
}

void RotateSelectedPickObjectsCommand::undo(engine::JobState*) {
    auto const count = undo_mementos.size();
    if (count == 0) {
        return;
    }
    for (auto index = count - 1; index != static_cast<std::size_t>(-1); --index) {
        auto* const memento = undo_mementos[index].get();
        if (memento == nullptr) {
            continue;
        }
        auto* const pick_object = park->pick_object_at_index(as_memento(memento)->pick_argument);
        ASSERT(pick_object != nullptr);
        as_pick_object(pick_object)->restore_pick_memento(memento);
    }
}

void RotateSelectedPickObjectsCommand::stop_modifying() {
    for (auto const& entry : undo_mementos) {
        auto* const memento = entry.get();
        if (memento == nullptr) {
            continue;
        }
        auto* const pick_object = park->pick_object_at_index(as_memento(memento)->pick_argument);
        ASSERT(pick_object != nullptr);
        auto created = as_pick_object(pick_object)->create_pick_memento(as_memento(memento)->pick_index, as_memento(memento)->pick_argument);
        if (created == nullptr) {
            continue;
        }
        redo_mementos.push_back(std::move(created));
    }
}

void RotateSelectedPickObjectsCommand::modify_to(double angle) {
    auto const radians = engine::radians(angle);
    auto const half_angle = radians * 0.5;
    auto const sine = std::sin(half_angle);
    auto const cosine = std::cos(half_angle);
    engine::Quaternion<double> const rotation = {.x = sine * axis.x, .y = sine * axis.y, .z = sine * axis.z, .w = cosine};
    engine::Matrix4x3rm<double> transform;
    rotation.to_matrix(transform);
    transform.rows[0][3] = pivot.x + transform.rows[0][3];
    transform.rows[1][3] = pivot.y + transform.rows[1][3];
    transform.rows[2][3] = pivot.z + transform.rows[2][3];
    transform.translate_locally(-pivot.x, -pivot.y, -pivot.z);
    engine::Vector3<double> const scaled_axis = {.x = axis.x * radians, .y = axis.y * radians, .z = axis.z * radians};
    auto const count = undo_mementos.size();
    if (count == 0) {
        return;
    }
    bool changed = false;
    for (std::size_t index = 0; index != count; ++index) {
        auto* const memento = undo_mementos[index].get();
        if (memento == nullptr) {
            continue;
        }
        auto* const object = park->pick_object_at_index(as_memento(memento)->pick_argument);
        ASSERT(object != nullptr);
        auto* const vertex = dynamic_cast<NLVertex*>(static_cast<PickObject*>(object));
        if (vertex != nullptr) {
            as_pick_object(vertex)->restore_pick_memento(memento);
            vertex->position = transform.transform_point(vertex->position);
            auto* const coaster = const_cast<NLCoaster*>(vertex->owner_track->coaster());
            std::uint32_t const changes = 1;
            coaster->add_changes(changes);
            changed = true;
            continue;
        }
        auto* const roll_point = dynamic_cast<RollPoint*>(static_cast<PickObject*>(object));
        if (roll_point != nullptr) {
            as_pick_object(roll_point)->restore_pick_memento(memento);
            auto placement = engine::Matrix4x3rm<double>::identity();
            for (auto const& entry : frames) {
                if (entry.pick_object == roll_point) {
                    placement = entry.frame;
                    break;
                }
            }
            placement = transform * placement;
            auto const roll = roll_angle(placement, VerticalTolerance::degrees_45);
            roll_point->vertical = roll.vertical;
            roll_point->angle_in_degrees = roll.angle * 0x1.ca5dc1a63c1f8p5;
            auto* const coaster = const_cast<NLCoaster*>(roll_point->base_track->coaster());
            std::uint32_t const changes = 8;
            coaster->add_changes(changes);
            changed = true;
            continue;
        }
        auto* const special_track = dynamic_cast<SpecialTrackPickObject*>(static_cast<PickObject*>(object));
        auto const pick_index = as_memento(memento)->pick_index;
        auto* const pick_object = as_pick_object(object);
        pick_object->restore_pick_memento(memento);
        auto const original = pick_object->pick_position(pick_index);
        auto const original_position = engine::Vector3<double>{.x = original.x, .y = original.y, .z = original.z};
        auto const moved = transform.transform_point(original_position);
        auto const delta = engine::Vector3<double>{.x = moved.x - original_position.x, .y = moved.y - original_position.y, .z = moved.z - original_position.z};
        changed = pick_object->modify_pick(memento, PickMoveType::translate_free, &delta) | changed;
        if (special_track != nullptr) {
            if (axis_aligned && pick_object->supports_move_type(PickMoveType::rotate_y, pick_index)) {
                changed = pick_object->modify_pick(memento, PickMoveType::rotate_y, &scaled_axis) | changed;
            }
            continue;
        }
        auto rotate_mode = PickMoveType::rotate_free;
        if (!pick_object->supports_move_type(PickMoveType::rotate_free, pick_index)) {
            if (!axis_aligned || !pick_object->supports_move_type(PickMoveType::rotate_y, pick_index)) {
                continue;
            }
            rotate_mode = PickMoveType::rotate_y;
        }
        changed = pick_object->modify_pick(memento, rotate_mode, &scaled_axis) | changed;
    }
    if (changed) {
        park->update_changes(this);
    }
}

void RotateSelectedPickObjectsCommand::start_modifying() {
    std::vector<TrackVertexIndices> tracks;
    {
        PickObjectCallback callback = [this, &tracks](void* object, std::int64_t index, std::uint64_t) {
            return collect_vertex(&tracks, object, index);
        };
        park->apply_lambda_pick_object_iterator(PickVisitMode::single, &callback);
    }
    {
        PickObjectCallback callback = [this, &tracks](void* object, std::int64_t index, std::uint64_t) {
            return collect_roll_point(&tracks, object, index);
        };
        park->apply_lambda_pick_object_iterator(PickVisitMode::single, &callback);
    }
    {
        PickObjectCallback callback = [this](void* object, std::int64_t index, std::uint64_t) {
            return collect_special_track(object, index);
        };
        park->apply_lambda_pick_object_iterator(PickVisitMode::single, &callback);
    }
    {
        PickObjectCallback callback = [this](void* object, std::int64_t index, std::uint64_t) {
            return collect_other(object, index);
        };
        park->apply_lambda_pick_object_iterator(PickVisitMode::single, &callback);
    }
}

engine::IntrusivePointer<NLCommand> RotateSelectedPickObjectsCommand::create(Park* park, engine::Vector3<double> const* axis,
                                                                             engine::Vector3<double> const* pivot, std::uint32_t const* shortcut_mask) {
    auto const layer_mask = static_cast<std::int32_t>(*shortcut_mask);
    return engine::IntrusivePointer<NLCommand>{new RotateSelectedPickObjectsCommand(park, axis, pivot, &layer_mask)};
}
}
