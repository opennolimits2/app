#include "engine/vertex_attribute_arrays.hpp"

#include <cstdint>

namespace engine {
void VertexAttributeArrays::allocate(std::int8_t& array) {
    if (array != -1) {
        return;
    }
    array = static_cast<std::int8_t>(next_array);
    next_array = static_cast<std::uint8_t>(next_array + 1);
}
}
