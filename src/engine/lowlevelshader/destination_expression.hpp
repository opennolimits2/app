#pragma once

#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstdint>
#include <set>

namespace engine::lowlevelshader::parser {
struct DestinationExpression {
    char const* identifier = nullptr;
    std::uint8_t mask = 0;
    DestinationSpecial special{};

    DestinationExpression() = default;
    DestinationExpression(char const* const& identifier, std::uint8_t mask);
    explicit DestinationExpression(DestinationSpecial special);
};
}
