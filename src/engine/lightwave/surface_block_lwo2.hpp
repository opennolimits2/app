#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
enum class OpacityType_LWO2 {
    normal = 0,
    subtractive = 1,
    difference = 2,
    multiply = 3,
    divide = 4,
    alpha = 5,
    texture_displacement = 6,
    additive = 7,
};

struct SurfaceBlock_LWO2 {
    std::string ordinal;
    float opacity = 0;
    OpacityType_LWO2 opacity_type = OpacityType_LWO2::normal;
    bool enabled = false;
    bool is_image_map = false;

    virtual ~SurfaceBlock_LWO2() = default;
    bool ordinal_precedes(SurfaceBlock_LWO2 const& other) const;
};
}
