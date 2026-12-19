#pragma once

#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct AxisAngle {
    engine::Vector3<float> axis;
    float angle = 0;

    void euler_rotation_to_axis_angle(float x, float y, float z);
};
}
