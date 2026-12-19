#include "engine/in_reg_expr.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
namespace {
constexpr std::int32_t LAST_COMPONENT_COUNT = 4;
}

std::int32_t InRegExpr::resolve_width(ParserImpl* parser) {
    char const* message = nullptr;
    if (source == RegisterBank::output) {
        if (index == 0) {
            return LAST_COMPONENT_COUNT;
        }
        message = "invalid out reg index";
    } else if (source != RegisterBank::input) {
        message = "unknown reg";
    } else {
        if (index >= 0) {
            return LAST_COMPONENT_COUNT;
        }
        message = "invalid in reg index";
    }
    parser->report_error(line, message);
    return 0;
}

void InRegExpr::emit(std::int32_t width, ParserImpl*, Program* program) const {
    if (width == 0) {
        return;
    }
    if (source == RegisterBank::output) {
        program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::push_output));
        return;
    }
    if (source != RegisterBank::input) {
        return;
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::push_channel));
    auto const bytes = std::bit_cast<std::array<std::uint8_t, 4>>(index);
    for (auto const byte : bytes) {
        program->emit_instruction_byte(byte);
    }
}
}
