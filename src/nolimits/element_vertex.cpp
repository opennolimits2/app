#include "nolimits/element_vertex.hpp"

#include "engine/vector.hpp"
#include "nolimits/park_read_chunks.hpp"

namespace nolimits {
engine::Vector3<double> ElementVertex::spatial_position() const {
    return {.x = position.x, .y = position.y, .z = position.z};
}
}
