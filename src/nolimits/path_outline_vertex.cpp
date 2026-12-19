#include "nolimits/path_outline_vertex.hpp"

#include "engine/vector.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/path_geometry.hpp"

namespace nolimits {
engine::Vector3<float> PathOutlineVertex::offset_vertex(float margin) const {
    auto const scaled_normal_x = normal_x * margin;
    auto const scaled_normal_z = normal_z * margin;
    return {.x = scaled_normal_x + position.x, .y = 0.0f + position.y, .z = scaled_normal_z + position.z};
}
}
