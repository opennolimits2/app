#include "engine/swizzle_expr.hpp"

#include "engine/allege.hpp"
#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
std::int32_t SwizzleExpr::resolve_width(ParserImpl* parser) {
    source_dimension = expression->resolve_width(parser);
    if (static_cast<std::uint32_t>(source_dimension - 1) > 3) {
        parser->report_error(line, "cannot apply swizzle");
        return 0;
    }
    if (source_dimension == 1) {
        parser->report_error(line, "scalars cannot have swizzle");
        return 0;
    }
    auto const lacks_z = source_dimension == 2;
    auto const lacks_w = source_dimension != 4;
    swizzle = {};
    swizzle_dimension = 0;
    auto const length = mask.size();
    auto invalid = false;
    auto has_z = false;
    auto has_w = false;
    if (length >= 1 && length <= 4) {
        swizzle_dimension = static_cast<std::uint8_t>(length);
        for (std::size_t index = 0; index < length; ++index) {
            auto selector = ShaderComponent::x;
            switch (mask[index]) {
            case 'x':
            case 'r':
                break;
            case 'y':
            case 'g':
                selector = ShaderComponent::y;
                break;
            case 'z':
            case 'b':
                selector = ShaderComponent::z;
                has_z = true;
                break;
            case 'w':
            case 'a':
                selector = ShaderComponent::w;
                has_w = true;
                break;
            default:
                invalid = true;
                break;
            }
            swizzle[index] = selector;
        }
    } else {
        invalid = true;
    }
    if (invalid) {
        auto const message = "unknown swizzle: " + mask;
        parser->report_error(line, message.c_str());
        return 0;
    }
    if (lacks_w && has_w) {
        parser->report_error(line, "source has no .w");
        return 0;
    }
    if (lacks_z && has_z) {
        parser->report_error(line, "source has no .z");
        return 0;
    }
    return static_cast<std::int32_t>(length);
}

void SwizzleExpr::emit(std::int32_t width, ParserImpl* parser, Program* program) const {
    if (width == 0) {
        return;
    }
    expression->emit(source_dimension, parser, program);
    auto const count = static_cast<std::uint8_t>(width < 5 ? width : 0);
    ASSERT(swizzle_dimension == count);
    if (static_cast<std::uint8_t>(count - 1) > 3) {
        return;
    }
    auto identity = true;
    for (std::size_t index = 0; index < count; ++index) {
        if (static_cast<std::size_t>(swizzle[index]) != index) {
            identity = false;
            break;
        }
    }
    if (identity) {
        return;
    }
    std::array<std::uint8_t, 4> seen{};
    auto in_place = true;
    for (std::size_t index = 0; index < count; ++index) {
        auto const selector = static_cast<std::size_t>(swizzle[index]);
        if (seen[selector] != 0) {
            in_place = false;
            break;
        }
        if (index != selector) {
            seen[index] = 1;
        }
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(in_place ? Instruction::swizzle_in_place : Instruction::swizzle_copy));
    program->emit_instruction_byte(swizzle_dimension);
    std::uint32_t packed = 0;
    for (std::size_t index = 0; index < swizzle_dimension; ++index) {
        packed |= static_cast<std::uint32_t>(swizzle[index]) << (2 * index);
    }
    program->emit_instruction_byte(static_cast<std::uint8_t>(packed));
}
}
