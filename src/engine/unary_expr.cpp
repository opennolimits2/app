#include "engine/unary_expr.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
std::int32_t UnaryExpr::resolve_width(ParserImpl* parser) {
    if (operation == '+' || operation == '-') {
        return operand->resolve_width(parser);
    }
    parser->report_error(line, "unknown unary op");
    return 0;
}

void UnaryExpr::emit(std::int32_t width, ParserImpl* parser, Program* program) const {
    if (width == 0) {
        return;
    }
    operand->emit(width, parser, program);
    auto const count = static_cast<std::uint8_t>(width < 5 ? width : 0);
    if (operation == '-') {
        program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::negate));
        program->emit_instruction_byte(count);
    }
}
}
