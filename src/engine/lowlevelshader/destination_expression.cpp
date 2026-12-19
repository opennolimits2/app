#include "engine/lowlevelshader/destination_expression.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
DestinationExpression::DestinationExpression(char const* const& identifier, std::uint8_t mask)
    : identifier(identifier), mask(mask), special(DestinationSpecial::none) {}

DestinationExpression::DestinationExpression(DestinationSpecial special) : identifier(empty_identifier()), mask(0), special(special) {}
}
