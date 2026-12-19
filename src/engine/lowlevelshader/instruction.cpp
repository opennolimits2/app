#include "engine/lowlevelshader/instruction.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader {
void Instruction::set_location(parser::ParserLocation const& location) {
    source_line = location.line;
    source_index = location.source_index;
}

void Instruction::set_operand_count(std::int32_t count) {
    operand_count = static_cast<std::uint8_t>(count);
}
}
