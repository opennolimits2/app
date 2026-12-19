#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader::parser {
struct ArgumentList {
    std::int32_t count = 0;
    bool overflow = false;
    std::array<SourceExpression, 16> arguments{};

    void add(SourceExpression const& expression);
};
}
