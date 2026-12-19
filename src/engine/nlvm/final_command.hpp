#pragma once

#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/vm_opcode.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
struct FinalFields;

struct FinalCommand {
    std::int32_t operand;
    std::int32_t constant_type;
    std::int32_t second_operand;
    std::int32_t third_operand;
    std::int32_t line;
    std::int32_t stack_words;
    Opcode opcode;
    bool reached = false;
    bool pending = false;
    std::string comment;

    FinalCommand() {}
    void fill_load_constant(Opcode new_opcode, std::uint16_t constant_pool_index, char new_constant_type, SourceLocation const& location);
    void fill_constant(Opcode new_opcode, SourceLocation const& location);
    void fill_immediate(Opcode new_opcode, std::int32_t value, SourceLocation const& location);
    void fill_fields(Opcode new_opcode, FinalFields const& fields, SourceLocation const& location);
    bool is_reachable() const;
    void process_unknown_opcode() const;
};
}
