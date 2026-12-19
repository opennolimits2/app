#include "engine/htmlbrowser/element_position.hpp"

#include "engine/htmlbrowser/h_element.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
void ElementPosition::assign_closest(IntrusivePointer<HElement> const& closest_element, std::int32_t closest_position) {
    position = closest_position;
    element = closest_element;
}
}
