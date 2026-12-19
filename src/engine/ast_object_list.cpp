#include "engine/ast_object_list.hpp"

#include "engine/allege.hpp"
#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/runtime_exception.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
bool AstObjectList::compile_pixel_program(ParserImpl* parser, Program* program) {
    if (statements != nullptr) {
        statements->emit(parser, program);
    }
    program->instructions.push_back(static_cast<std::uint8_t>(Instruction::end));
    auto const has_error = parser->has_error;
    auto const* cursor = program->instructions.data();
    std::uint64_t maximum_depth = 0;
    if (has_error) {
        program->instructions.clear();
    } else if (!program->instructions.empty()) {
        std::uint64_t depth = 0;
        auto const push = [&] {
            auto const pushed = depth + 1;
            if (pushed > maximum_depth) {
                maximum_depth = pushed;
            }
            depth = pushed;
        };
        for (;;) {
            auto const opcode = *cursor;
            auto const* const following = cursor + 1;
            switch (static_cast<Instruction>(opcode)) {
            case Instruction::push_constant:
            case Instruction::push_channel:
                push();
                cursor += 5;
                break;
            case Instruction::push_output:
                push();
                cursor = following;
                break;
            case Instruction::store_output:
                ASSERT((depth != 0));

                depth -= 1;
                cursor += 2;
                break;
            case Instruction::swizzle_copy:
            case Instruction::swizzle_in_place:
                ASSERT((depth != 0));

                cursor += 3;
                break;
            case Instruction::copy_first_to_second:
            case Instruction::spread_first:
            case Instruction::spread_first_to_all:
            case Instruction::saturate_scalar:
                cursor = following;
                ASSERT((depth != 0));

                break;
            case Instruction::combine_two:
            case Instruction::power_scalar:
                ASSERT((depth > 1));

                depth -= 1;
                cursor = following;
                break;
            case Instruction::combine_three:
                ASSERT((depth > 2));

                depth -= 2;
                cursor = following;
                break;
            case Instruction::combine_four:
                ASSERT((depth > 3));

                depth -= 3;
                cursor = following;
                break;
            case Instruction::add:
            case Instruction::subtract:
            case Instruction::multiply:
            case Instruction::divide:
            case Instruction::minimum:
            case Instruction::maximum:
            case Instruction::power:
                ASSERT((depth > 1));

                depth -= 1;
                cursor += 2;
                break;
            case Instruction::linear_interpolate:
                ASSERT((depth > 2));

                depth -= 2;
                cursor += 2;
                break;
            case Instruction::negate:
            case Instruction::saturate:
            case Instruction::square:
            case Instruction::square_root:
                ASSERT((depth != 0));

                cursor += 2;
                break;
            case Instruction::end:
                ASSERT((depth == 0));

                program->stack_size = maximum_depth;
                return !has_error;
            default:
                throw_runtime_exception("internal error: unknown instruction");
            }
        }
    }
    program->stack_size = maximum_depth;
    return !has_error;
}
}
