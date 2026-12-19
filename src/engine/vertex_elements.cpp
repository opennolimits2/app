#include "engine/vertex_elements.hpp"

#include "engine/allege.hpp"
#include "engine/vertex_format.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t MAXIMUM_ARRAYS = 0x20;
}

bool VertexElements::equals(VertexElements const& other) const {
    if (other.element_count != element_count) {
        return false;
    }
    for (std::size_t index = 0; index < element_count; ++index) {
        auto const& other_element = other.elements[index];
        auto const& element = elements[index];
        if (other_element.semantic != element.semantic || other_element.broadcast != element.broadcast) {
            return false;
        }
        if (other_element.components != element.components || other_element.array != element.array) {
            return false;
        }
    }
    return true;
}

void VertexElements::add_element(std::uint8_t semantic, bool broadcast, std::uint32_t array, VertexElementComponents components) {
    auto const count = element_count;
    ASSERT(count <= 0x3f);
    ASSERT(array < MAXIMUM_ARRAYS);
    auto& element = elements[count];
    element.semantic = semantic;
    element.broadcast = broadcast;
    element.components = components;
    element.array = static_cast<std::uint8_t>(array);
    element_count = static_cast<std::uint8_t>(count + 1);
}
}
