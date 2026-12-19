#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>

namespace engine {
struct HeadMountedPose {
    Matrix4x3rm<float> matrix;
    float trigger = 0;
    float reserved_axis = 0;
    Vector2<float> stick;
    std::array<float, 5> finger_curls{};
};
}
