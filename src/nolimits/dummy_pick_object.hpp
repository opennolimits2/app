#pragma once

#include "engine/entity.hpp"
#include "engine/frustum.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_move_type.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>

namespace nolimits {
struct DummyPickObject : PickObject {
    bool pick_available(std::uint64_t index) const override;
    void set_pick_selected(bool selected, std::uint64_t index) override;
    bool pick_selected(std::uint64_t index) const override;
    std::uint64_t pick_count() const override;
    PickChangeFlags modification_flags() const override;
    engine::IntrusivePointer<engine::RefObject> create_pick_memento(std::uint64_t index, std::uint64_t argument) override;
    bool restore_pick_memento(engine::RefObject* memento) override;
    bool modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) override;
    bool supports_move_type(PickMoveType type, std::uint64_t index) const override;
    engine::Vector3<float> pick_position(std::uint64_t index) const override;
};
}
