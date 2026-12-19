#pragma once

#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader::parser {
struct ParameterBinding {
    std::array<char const*, 5> parts{};
    ConstantVector constant{0.0f};
    std::array<BindingRange, 4> ranges{};
    bool binds_constant = false;

    ParameterBinding();
    BindingIndexShape range_mask() const;
};
}
