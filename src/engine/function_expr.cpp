#include "engine/function_expr.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
std::int32_t FunctionExpr::resolve_width(ParserImpl* parser) {
    auto& elements = parameters->parameters;
    auto const count = elements.size();
    auto const evaluated = std::min<std::size_t>(count, 4);
    for (std::size_t index = 0; index < evaluated; ++index) {
        parameter_widths[index] = elements[index]->resolve_width(parser);
        if (parameter_widths[index] == 0) {
            return 0;
        }
    }
    auto const first = parameter_widths[0];
    auto const second = parameter_widths[1];
    if (name == "saturate" && count == 1) {
        return first;
    }
    if ((name == "sqr" || name == "sqrt") && count == 1) {
        return first;
    }
    for (auto const* binary : {"pow", "min", "max"}) {
        if (name == binary && count == 2) {
            if (first == second) {
                return first;
            }
            parser->report_type_mismatch(line, binary, first, second);
            return 0;
        }
    }
    if (name == "lerp" && count == 3) {
        auto const third = parameter_widths[2];
        if (first != second) {
            parser->report_type_mismatch(line, "lerp", first, second);
            return 0;
        }
        if (first != third) {
            parser->report_type_mismatch(line, "lerp", first, third);
            return 0;
        }
        return first;
    }
    if (name == "vec4" && count == 1) {
        if (first == 1 || first == 4) {
            return 4;
        }
        parser->report_unsupported_parameters(line, "vec4");
        return 0;
    }
    if (name == "vec4" && count == 4) {
        if (first == 1 && second == 1 && parameter_widths[2] == 1 && parameter_widths[3] == 1) {
            return 4;
        }
        parser->report_unsupported_parameters(line, "vec4");
        return 0;
    }
    if (name == "vec3" && count == 1) {
        if ((first | 2) == 3) {
            return 3;
        }
        parser->report_unsupported_parameters(line, "vec3");
        return 0;
    }
    if (name == "vec3" && count == 3) {
        if (first == 1 && second == 1 && parameter_widths[2] == 1) {
            return 3;
        }
        parser->report_unsupported_parameters(line, "vec3");
        return 0;
    }
    if (name == "vec2" && count == 1) {
        if (static_cast<std::uint32_t>(first - 1) < 2) {
            return 2;
        }
        parser->report_unsupported_parameters(line, "vec2");
        return 0;
    }
    if (name == "vec2" && count == 2) {
        if (first == 1 && second == 1) {
            return 2;
        }
        parser->report_unsupported_parameters(line, "vec2");
        return 0;
    }
    auto const message = "unknown function: " + name + " with " + std::to_string(count) + " parameters";
    parser->report_error(line, message.c_str());
    return 0;
}

void FunctionExpr::emit(std::int32_t width, ParserImpl* parser, Program* program) const {
    if (width == 0) {
        return;
    }
    auto const count = static_cast<std::uint8_t>(width < 5 ? width : 0);
    auto& elements = parameters->parameters;
    auto const emit_parameter = [&](std::size_t index) { elements[index]->emit(parameter_widths[index], parser, program); };
    auto const emit_unary = [&](Instruction instruction) {
        emit_parameter(0);
        program->emit_instruction_byte(static_cast<std::uint8_t>(instruction));
        program->emit_instruction_byte(count);
    };
    auto const emit_binary = [&](Instruction instruction) {
        emit_parameter(0);
        emit_parameter(1);
        program->emit_instruction_byte(static_cast<std::uint8_t>(instruction));
        program->emit_instruction_byte(count);
    };
    if (name == "saturate") {
        if (width == 1) {
            emit_parameter(0);
            program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::saturate_scalar));
            return;
        }
        emit_unary(Instruction::saturate);
        return;
    }
    if (name == "sqr") {
        emit_unary(Instruction::square);
        return;
    }
    if (name == "sqrt") {
        emit_unary(Instruction::square_root);
        return;
    }
    if (name == "pow") {
        if (width == 1) {
            emit_parameter(0);
            emit_parameter(1);
            program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::power_scalar));
            return;
        }
        emit_binary(Instruction::power);
        return;
    }
    if (name == "min") {
        emit_binary(Instruction::minimum);
        return;
    }
    if (name == "max") {
        emit_binary(Instruction::maximum);
        return;
    }
    if (name == "lerp") {
        emit_parameter(0);
        emit_parameter(1);
        emit_parameter(2);
        program->emit_instruction_byte(static_cast<std::uint8_t>(Instruction::linear_interpolate));
        program->emit_instruction_byte(count);
        return;
    }
    auto const parameter_count = elements.size();
    struct Constructor {
        char const* function_name = nullptr;
        std::size_t scalar_count = 0;
        Instruction combine = Instruction::end;
        Instruction spread = Instruction::end;
    };
    static constexpr std::array CONSTRUCTORS = {
        Constructor{.function_name = "vec4", .scalar_count = 4, .combine = Instruction::combine_four, .spread = Instruction::spread_first_to_all},
        Constructor{.function_name = "vec3", .scalar_count = 3, .combine = Instruction::combine_three, .spread = Instruction::spread_first},
        Constructor{.function_name = "vec2", .scalar_count = 2, .combine = Instruction::combine_two, .spread = Instruction::copy_first_to_second},
    };
    for (auto const& constructor : CONSTRUCTORS) {
        if (name != constructor.function_name) {
            continue;
        }
        if (parameter_count == constructor.scalar_count) {
            for (std::size_t index = 0; index < constructor.scalar_count; ++index) {
                emit_parameter(index);
            }
            program->emit_instruction_byte(static_cast<std::uint8_t>(constructor.combine));
            return;
        }
        if (parameter_count == 1) {
            emit_parameter(0);
            if (parameter_widths[0] == 1) {
                program->emit_instruction_byte(static_cast<std::uint8_t>(constructor.spread));
            }
            return;
        }
        return;
    }
}
}
