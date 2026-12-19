#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::lightwave {
struct Surface_LWO2;

struct VertexNormalSample {
    Vector3<float> unit_normal;
    Vector3<float> normal;
    Surface_LWO2 const* surface = nullptr;
};

using VertexNormalSets = std::vector<std::vector<VertexNormalSample>>;
}
