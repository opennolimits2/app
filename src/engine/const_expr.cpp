#include "engine/const_expr.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
std::int32_t ConstExpr::resolve_width(ParserImpl*) {
    return 1;
}

void ConstExpr::emit(std::int32_t width, ParserImpl*, Program* program) const {
    if (width != 1) {
        return;
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::push_constant));
    for (auto const byte : std::bit_cast<std::array<std::uint8_t, 4>>(value)) {
        program->emit_instruction_byte(byte);
    }
}
}
