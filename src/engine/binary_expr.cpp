#include "engine/binary_expr.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
std::int32_t BinaryExpr::resolve_width(ParserImpl* parser) {
    if (operation != '*' && operation != '+' && operation != '-' && operation != '/') {
        parser->report_error(line, "unknown binary op");
        return 0;
    }
    left_width = left->resolve_width(parser);
    right_width = right->resolve_width(parser);
    auto const left_in_range = static_cast<std::uint32_t>(left_width - 1) <= 3;
    auto const right_in_range = static_cast<std::uint32_t>(right_width - 1) <= 3;
    auto compatible = false;
    if (left_in_range && right_in_range) {
        auto const scalar_left = left_width == 1;
        auto const vector_left = left_width != 1;
        auto const scalar_right = right_width == 1;
        compatible = left_width == right_width || (scalar_left && ((0xe >> (right_width - 1)) & 1) != 0) || (vector_left && scalar_right);
    }
    if (!compatible) {
        std::string message("binary op ");
        message.push_back(operation);
        parser->report_type_mismatch(line, message.c_str(), left_width, right_width);
        return 0;
    }
    auto const widest = std::max(static_cast<std::uint32_t>(left_width), static_cast<std::uint32_t>(right_width));
    auto const reduced = (widest - 1) & 0xff;
    return reduced >= 4 ? 0 : static_cast<std::int32_t>(reduced + 1);
}

void BinaryExpr::emit(std::int32_t width, ParserImpl* parser, Program* program) const {
    if (width == 0) {
        return;
    }
    auto const count = width < 5 ? width : 0;
    left->emit(left_width, parser, program);
    if (left_width == 1) {
        program->emit_spread(count);
    }
    right->emit(right_width, parser, program);
    if (right_width == 1) {
        program->emit_spread(count);
    }
    Instruction instruction;
    switch (operation) {
    case '*':
        instruction = Instruction::multiply;
        break;
    case '+':
        instruction = Instruction::add;
        break;
    case '-':
        instruction = Instruction::subtract;
        break;
    case '/':
        instruction = Instruction::divide;
        break;
    default:
        return;
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(instruction));
    program->emit_instruction_byte(static_cast<std::uint8_t>(count));
}
}
