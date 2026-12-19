#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>

namespace nolimits {
struct BaseTrack;

struct CustomTrackPickObject : PickObject {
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
    bool is_first_pick(std::uint64_t index) const;
    bool is_segment_pick(std::uint64_t index) const;

    BaseTrack* base_track = nullptr;
    bool track_selected = false;
};

}
