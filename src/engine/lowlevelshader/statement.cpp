#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader {
Statement::Statement(parser::ParserLocation const& location, StatementKind kind, std::int32_t operand_count)
    : name(empty_identifier()), kind(kind), location(location), operand_count(operand_count) {
    destination.identifier = empty_identifier();
    for (auto& operand : operands) {
        operand.identifier = empty_identifier();
    }
}
}
