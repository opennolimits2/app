#include "engine/ast_out_reg.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
void AstOutReg::emit_load(ParserImpl*, Program* program) const {
    program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::push_output));
    auto const selected = static_cast<std::uint32_t>(mask);
    auto const first = selected & 1;
    auto const second = selected >> 1 & 1;
    auto const gap_before_second = first == 0 && second != 0;
    auto count = second != 0 ? 1 + first : first;
    auto selectors = second != 0 ? 1u << (2 * first) : 0u;
    auto const incomplete = (~selected & 3) != 0 || gap_before_second;
    auto gap = (selected & 4) != 0 ? incomplete : gap_before_second;
    if ((selected & 4) != 0) {
        selectors = (2u << (count << 1 & 0xfe)) | selectors;
        count += 1;
    }
    if ((selected & 8) != 0) {
        gap = (count & 0xff) < 3 || gap;
        if (!gap) {
            return;
        }
        selectors |= 3u << ((count & 0xff) << 1);
        count += 1;
    } else if (!gap) {
        return;
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::swizzle_copy));
    program->emit_instruction_byte(static_cast<std::uint8_t>(count));
    program->emit_instruction_byte(static_cast<std::uint8_t>(selectors));
}

void AstOutReg::emit_store(std::int32_t width, ParserImpl*, Program* program) const {
    if (width == 0) {
        return;
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::store_output));
    program->emit_instruction_byte(static_cast<std::uint8_t>(mask));
}
}
