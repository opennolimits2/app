#include "engine/assign_stmt.hpp"

#include "engine/ast_out_reg.hpp"
#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
void AssignStmt::emit(ParserImpl* parser, Program* program) {
    auto* const destination = target;
    auto destination_width = destination->width;
    if (destination_width == 0) {
        parser->report_error(destination->line, "invalid out reg index");
        destination_width = destination->width;
    }
    auto const value_width = expression->resolve_width(parser);
    if (destination_width == 0 || value_width == 0) {
        return;
    }
    if (destination_width != value_width) {
        parser->report_type_mismatch(line, "assignment", destination_width, value_width);
        return;
    }
    auto const component_count = static_cast<std::uint8_t>(destination_width < 5 ? destination_width : 0);
    if (operation == "=") {
        expression->emit(destination_width, parser, program);
    } else if (operation == "+=") {
        destination->emit_load(parser, program);
        expression->emit(destination_width, parser, program);
        program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::add));
        program->emit_instruction_byte(component_count);
    } else if (operation == "-=") {
        destination->emit_load(parser, program);
        expression->emit(destination_width, parser, program);
        program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::subtract));
        program->emit_instruction_byte(component_count);
    } else {
        auto const message = std::string("unknown assign operator: '") + operation + "'";
        parser->report_error(line, message.c_str());
        return;
    }
    destination->emit_store(destination_width, parser, program);
}
}
