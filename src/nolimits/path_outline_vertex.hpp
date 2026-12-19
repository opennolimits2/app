#pragma once

#include "engine/axis_aligned_bounding_box.hpp"

namespace nolimits {
struct PathOutlineVertex {
    engine::Vector3<float> position;
    float normal_x;
    float normal_z;

    engine::Vector3<float> offset_vertex(float margin) const;
};
}
