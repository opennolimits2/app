#pragma once

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_handle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct CustomTrack;

struct NLVertex : SinglePickIndexPickObject {
    PickChangeFlags modification_flags() const override;
    engine::IntrusivePointer<engine::RefObject> create_pick_memento(std::uint64_t index, std::uint64_t argument) override;
    bool restore_pick_memento(engine::RefObject* memento) override;
    bool modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) override;
    bool supports_move_type(PickMoveType type, std::uint64_t index) const override;
    engine::Vector3<float> pick_position(std::uint64_t index) const override;
    void store(double x, double y, double z, double new_weight);
    void select_range_to_nearest_selected();

    bool locked = false;
    bool strict = false;
    CustomTrack* owner_track = nullptr;
    engine::Vector3<double> position = {};
    double weight = 1;
};

inline NLVertex* checked_vertex(std::vector<engine::IntrusivePointer<NLVertex>> const& vertices, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, vertices.size());
    return vertices[index].get();
}
}
