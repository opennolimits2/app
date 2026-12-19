#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader::parser {
struct ConstantVector {
    std::array<float, 4> values{};
    bool scalar = false;

    ConstantVector() = default;
    explicit ConstantVector(float value);
    ConstantVector(float first, float second, float third, float fourth);
};
}
