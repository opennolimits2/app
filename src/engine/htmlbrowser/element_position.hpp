#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace engine::htmlbrowser {
struct HElement;

struct ElementPosition {
    IntrusivePointer<HElement> element;
    std::int32_t position = -1;

    void assign_closest(IntrusivePointer<HElement> const& closest_element, std::int32_t closest_position);
};
}
