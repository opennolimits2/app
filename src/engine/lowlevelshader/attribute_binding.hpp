#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader::parser {
struct AttributeBinding {
    std::array<char const*, 3> parts{};
    bool centroid = false;
    bool no_perspective = false;
    std::int32_t index = 0;
    bool indexed = false;

    AttributeBinding();
};
}
