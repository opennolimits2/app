#pragma once

#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct Cylinder {
    Vector3<float> base;
    Vector3<float> axis;
    float radius = 0;
    float length = 0;

    std::int32_t intersect_ray(Vector3<float> const* origin, Vector3<float> const* direction, float* parameters) const;
};
}
