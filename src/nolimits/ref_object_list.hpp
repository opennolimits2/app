#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/entity.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct RefObjectList {
    std::vector<engine::IntrusivePointer<engine::RefObject>> elements;

    void append(engine::RefObject* object);
    void merge(RefObjectList const& other);
    void remove(engine::RefObject* object);
    bool contains(engine::RefObject const* object) const;
    bool empty() const;
    std::size_t size() const;
    engine::RefObject* at(std::int32_t index) const;
};
}
