#include "engine/nlvm/final_command.hpp"

#include "engine/nlvm/nlvm_assembler.hpp"

#include <cstdint>

namespace engine::nlvm {
void FinalCommand::fill_load_constant(Opcode new_opcode, std::uint16_t constant_pool_index, char new_constant_type,
                                      SourceLocation const& location) {
    opcode = new_opcode;
    operand = constant_pool_index;
    constant_type = new_constant_type;
    second_operand = 0;
    third_operand = 0;
    line = location.line;
}

void FinalCommand::fill_constant(Opcode new_opcode, SourceLocation const& location) {
    opcode = new_opcode;
    line = location.line;
    operand = 0;
    constant_type = 0;
    second_operand = 0;
    third_operand = 0;
}

void FinalCommand::fill_immediate(Opcode new_opcode, std::int32_t value, SourceLocation const& location) {
    opcode = new_opcode;
    operand = value;
    constant_type = 0;
    second_operand = 0;
    line = location.line;
    third_operand = 0;
}

void FinalCommand::fill_fields(Opcode new_opcode, FinalFields const& fields, SourceLocation const& location) {
    opcode = new_opcode;
    line = location.line;
    operand = fields.operand;
    constant_type = fields.constant_type;
    second_operand = fields.second_operand;
    third_operand = fields.third_operand;
}

bool FinalCommand::is_reachable() const {
    return reached || opcode == Opcode::comment;
}
}
