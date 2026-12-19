#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/pick_move_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <typeinfo>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct Park;
struct PickObject;
struct EditorSnap;

struct ModifySelectedPickObjectsCommand : ParkCommand {
    std::int64_t pick_index = 0;
    std::vector<engine::IntrusivePointer<engine::RefObject>> undo_mementos;
    std::vector<engine::IntrusivePointer<engine::RefObject>> redo_mementos;
    std::vector<engine::IntrusivePointer<PickObject>> temp_modify_objects;
    engine::Matrix4x3rm<double> frame;
    engine::Vector3<double> pivot;
    std::int32_t layer_mask = 0;
    PickMoveType move_type = PickMoveType::none;
    bool first_execution = false;
    bool mergeable = false;

    ModifySelectedPickObjectsCommand(Park* owner, std::int32_t const* new_layer_mask, bool keyboard_move, PickMoveType new_move_type,
                                       std::int64_t new_pick_index, engine::Matrix4x3rm<double> const* new_frame, engine::Vector3<double> const* new_pivot);
    ~ModifySelectedPickObjectsCommand() override;
    void store_redo_mementos();
    bool execute(engine::JobState* job_state) override;
    bool merge(NLCommand* previous) override;
    void undo(engine::JobState* job_state) override;
    void modify(engine::Vector3<double> const* delta, EditorSnap const* snap);
    bool collect_pick_object(void* object, std::int64_t index);
};

}
