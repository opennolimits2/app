#include "nolimits/commands/modify_selected_pick_objects_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/compute_restrictions_command.hpp"
#include "nolimits/commands/delete_track_point_sub_command.hpp"
#include "nolimits/editor_snap.hpp"
#include "nolimits/lambda_pick_object_iterator.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_memento.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_point.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
bool contains_only_compute_restrictions(std::vector<engine::IntrusivePointer<NLCommand>> const& commands) {
    for (auto const& entry : commands) {
        if (entry == nullptr) {
            return false;
        }
        if (dynamic_cast<ComputeRestrictionsCommand*>(entry.get()) == nullptr) {
            return false;
        }
    }
    return true;
}
}

bool ModifySelectedPickObjectsCommand::collect_pick_object(void* object, std::int64_t index) {
    auto* const pick_object = as_pick_object(object);
    auto const flags = pick_object->modification_flags();
    if ((layer_mask & flags.flags) == 0) {
        return true;
    }
    auto const count = pick_object->pick_count();
    for (std::uint64_t sub_index = 0; sub_index != count; ++sub_index) {
        if (!pick_object->pick_selected(static_cast<std::int64_t>(sub_index))) {
            continue;
        }
        auto memento = pick_object->create_pick_memento(sub_index, static_cast<std::uint64_t>(index));
        if (memento == nullptr) {
            continue;
        }
        temp_modify_objects.push_back(engine::IntrusivePointer<PickObject>::retained(pick_object));
        try {
            undo_mementos.push_back(std::move(memento));
        } catch (...) {
            temp_modify_objects.pop_back();
            throw;
        }
    }
    return true;
}

ModifySelectedPickObjectsCommand::~ModifySelectedPickObjectsCommand() = default;

void ModifySelectedPickObjectsCommand::store_redo_mementos() {
    auto const count = undo_mementos.size();
    for (std::size_t index = 0; index != count; ++index) {
        auto const* const modification = as_memento(undo_mementos[index].get());
        if (modification == nullptr) {
            continue;
        }
        auto* const temp_object = temp_modify_objects[index].get();
        ASSERT(temp_object != nullptr);
        auto memento = temp_object->create_pick_memento(modification->pick_index, modification->pick_argument);
        if (memento.get() == nullptr) {
            continue;
        }
        redo_mementos.push_back(std::move(memento));
    }
    temp_modify_objects.clear();
}

bool ModifySelectedPickObjectsCommand::execute(engine::JobState* job_state) {
    bool changed = false;
    if (first_execution) {
        first_execution = false;
        changed = !undo_mementos.empty();
    } else {
        auto const memento_count = redo_mementos.size();
        for (std::size_t index = 0; index != memento_count; ++index) {
            auto* const memento = redo_mementos[index].get();
            auto* const pick_object = park->pick_object_at_index(as_memento(memento)->pick_argument);
            ASSERT(pick_object != nullptr);
            changed = as_pick_object(pick_object)->restore_pick_memento(memento) | changed;
        }
    }
    std::vector<engine::IntrusivePointer<NLCommand>> created;
    auto const created_count = redo_mementos.size();
    created.reserve(created_count);
    for (std::size_t index = 0; index != created_count; ++index) {
        auto* const memento = redo_mementos[index].get();
        auto* const pick_object = park->pick_object_at_index(as_memento(memento)->pick_argument);
        if (pick_object == nullptr) {
            continue;
        }
        auto* const track_point = as_pick_object(pick_object)->as_track_point();
        if (track_point == nullptr || !track_point->ignored) {
            continue;
        }
        auto* const roll_point = track_point->as_roll_point();
        if (roll_point != nullptr && (roll_point->is_track_start || roll_point->is_track_end)) {
            continue;
        }
        track_point->set_pick_selected(false, 0);
        auto* const owner_park = park;
        created.emplace_back(new DeleteTrackPointSubCommand(owner_park, track_point));
    }
    for (auto const& entry : created) {
        add_following(job_state, entry.get());
    }
    return changed;
}

bool ModifySelectedPickObjectsCommand::merge(NLCommand* previous) {
    if (!mergeable) {
        return false;
    }
    if (previous == nullptr || previous == this) {
        return false;
    }
    auto* const other = dynamic_cast<ModifySelectedPickObjectsCommand*>(previous);
    if (other == nullptr) {
        return false;
    }
    if (!other->mergeable || move_type != other->move_type || pick_index != other->pick_index || layer_mask != other->layer_mask ||
        frame != other->frame) {
        return false;
    }
    if (!preceding_commands.empty()) {
        return false;
    }
    if (!other->preceding_commands.empty()) {
        return false;
    }
    if (!contains_only_compute_restrictions(following_commands)) {
        return false;
    }
    if (!contains_only_compute_restrictions(other->following_commands)) {
        return false;
    }
    other->append_following_commands(*this);
    other->redo_mementos.insert(other->redo_mementos.end(), redo_mementos.begin(), redo_mementos.end());
    other->undo_mementos.insert(other->undo_mementos.end(), undo_mementos.begin(), undo_mementos.end());
    return true;
}

void ModifySelectedPickObjectsCommand::undo(engine::JobState*) {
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

ModifySelectedPickObjectsCommand::ModifySelectedPickObjectsCommand(Park* owner, std::int32_t const* new_layer_mask, bool keyboard_move,
                                                                       PickMoveType new_move_type, std::int64_t new_pick_index,
                                                                       engine::Matrix4x3rm<double> const* new_frame, engine::Vector3<double> const* new_pivot)
    : ParkCommand(owner),
      pick_index(new_pick_index),
      frame(*new_frame),
      pivot(*new_pivot),
      layer_mask(*new_layer_mask),
      move_type(new_move_type),
      first_execution(true),
      mergeable(keyboard_move) {
    set_name("Modify");
    {
        PickObjectCallback collect = [this](void* object, std::int64_t index, std::uint64_t) {
            return collect_pick_object(object, index);
        };
        owner->apply_lambda_pick_object_iterator(PickVisitMode::single, &collect);
    }
    ASSERT(undo_mementos.size() == temp_modify_objects.size());
}

void ModifySelectedPickObjectsCommand::modify(engine::Vector3<double> const* delta, EditorSnap const* snap) {
    engine::Vector3<double> change;
    switch (move_type) {
    case PickMoveType::translate_x:
    case PickMoveType::rotate_frame_x:
    case PickMoveType::rotate_x:
        change.x = delta->x;
        break;
    case PickMoveType::translate_y:
        change.y = delta->y;
        break;
    case PickMoveType::translate_z:
        change.z = delta->z;
        break;
    case PickMoveType::translate_frame_free: {
        auto inverse = frame;
        frame.invert_similarity_into(inverse);
        change = inverse.rotate_vector(*delta);
        snap->snap_position(&change);
        change = frame.rotate_vector(change);
        break;
    }
    case PickMoveType::translate_frame_x:
    case PickMoveType::translate_frame_y:
    case PickMoveType::translate_frame_z: {
        engine::Vector3<double> axis;
        if (move_type == PickMoveType::translate_frame_x) {
            axis.x = 1.0;
        } else if (move_type == PickMoveType::translate_frame_y) {
            axis.y = 1.0;
        } else {
            axis.z = 1.0;
        }
        auto const direction = frame.rotate_vector(axis);
        auto distance = direction.x * delta->x + direction.y * delta->y + direction.z * delta->z;
        snap->snap_distance(&distance);
        change = {.x = direction.x * distance, .y = direction.y * distance, .z = direction.z * distance};
        break;
    }
    case PickMoveType::rotate_frame_y:
    case PickMoveType::rotate_y:
        change.y = delta->x;
        break;
    case PickMoveType::rotate_frame_z:
    case PickMoveType::rotate_z:
        change.z = delta->x;
        break;
    default:
        change = *delta;
        break;
    }
    if (move_type >= PickMoveType::translate_free && move_type <= PickMoveType::translate_z) {
        engine::Vector3<double> snapped = {.x = change.x + pivot.x, .y = change.y + pivot.y, .z = change.z + pivot.z};
        snap->snap_position(&snapped);
        change = {.x = snapped.x - pivot.x, .y = snapped.y - pivot.y, .z = snapped.z - pivot.z};
    }
    bool changed = false;
    for (std::size_t index = 0; index != undo_mementos.size(); ++index) {
        auto* const memento = undo_mementos[index].get();
        if (memento == nullptr) {
            continue;
        }
        auto* const temp_object = temp_modify_objects[index].get();
        ASSERT(temp_object != nullptr);
        changed = as_pick_object(temp_object)->modify_pick(memento, move_type, &change) | changed;
    }
    if (changed) {
        park->update_changes(this);
    }
}
}
