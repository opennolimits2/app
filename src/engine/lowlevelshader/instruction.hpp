#pragma once

#include "engine/lowlevelshader/low_level_shader_instruction.hpp"
#include "engine/lowlevelshader/register.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {
namespace parser {
struct ParserLocation;
}

struct Instruction {
    std::string comment;
    std::int32_t source_line = 0;
    std::int32_t source_index = 0;
    Opcode opcode = Opcode::none;
    std::uint8_t operand_count = 0;
    bool saturate = false;
    std::string destination;
    std::uint8_t destination_mask = 0;
    DestinationType destination_type{};
    std::array<Register, 16> in_registers;

    void set_location(parser::ParserLocation const& location);
    void set_operand_count(std::int32_t count);
};
}
