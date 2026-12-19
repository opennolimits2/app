#pragma once

#include "engine/ref_object.hpp"

#include <cstdint>

namespace nolimits {

struct NLPickMemento : engine::RefObject {
    std::uint64_t pick_index = 0;
    std::uint64_t pick_argument = 0;
    std::int64_t selected_pick_index = -1;
    bool pick_selected = false;

    NLPickMemento(std::uint64_t index, std::uint64_t argument, bool selected)
        : pick_index(index), pick_argument(argument), pick_selected(selected) {}
};

inline NLPickMemento* as_memento(engine::RefObject* object) {
    return static_cast<NLPickMemento*>(object);
}
}
