#pragma once

#include "engine/vector.hpp"

#include <vector>

namespace engine {

struct TangentSpace {
    Vector3<float> tangent;
    Vector3<float> binormal;
};

using TangentSpaceCache = std::vector<TangentSpace>;

}
