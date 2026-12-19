#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

namespace engine {
struct ViewLevelOfDetail {
    float distance_bias = 0;
    float distance_scale = 0;
    Vector3<float> position;
    Vector3<float> view_direction;

    static ViewLevelOfDetail& current();
};
}
