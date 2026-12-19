#pragma once

#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader {
struct PreFlightSubConst {
    std::array<float, 4> values{};
    std::int32_t count = 0;
    std::int32_t extra_consts_index = -1;
    std::int32_t component = -1;

    bool add(parser::ConstantVector const& constant);
};
}
