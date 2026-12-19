#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"
#include "engine/lowlevelshader/pre_flight_sub_const.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace engine::lowlevelshader {

namespace {

struct BuiltinInstruction {
    char const* name;
    Opcode opcode;
    bool saturate;
    bool scalar;
};

constexpr std::array ONE_OPERAND_INSTRUCTIONS = {
    BuiltinInstruction{.name = "rsq", .opcode = Opcode::reciprocal_square_root, .saturate = false, .scalar = true},
    BuiltinInstruction{.name = "rcp", .opcode = Opcode::reciprocal, .saturate = false, .scalar = true},
    BuiltinInstruction{.name = "ex2", .opcode = Opcode::exponent_base_two, .saturate = false, .scalar = true},
    BuiltinInstruction{.name = "ex2_sat", .opcode = Opcode::exponent_base_two, .saturate = true, .scalar = true},
    BuiltinInstruction{.name = "lg2", .opcode = Opcode::logarithm_base_two, .saturate = false, .scalar = true},
    BuiltinInstruction{.name = "frc", .opcode = Opcode::fraction, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "lit", .opcode = Opcode::lighting, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "abs", .opcode = Opcode::absolute, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "abs_sat", .opcode = Opcode::absolute, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "mov", .opcode = Opcode::move, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "mov_sat", .opcode = Opcode::move, .saturate = true, .scalar = false},
};

constexpr std::array TWO_OPERAND_INSTRUCTIONS = {
    BuiltinInstruction{.name = "add", .opcode = Opcode::add, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "add_sat", .opcode = Opcode::add, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "sub", .opcode = Opcode::subtract, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "sub_sat", .opcode = Opcode::subtract, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "dst", .opcode = Opcode::distance, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "sge", .opcode = Opcode::set_greater_equal, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "slt", .opcode = Opcode::set_less_than, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "dp2", .opcode = Opcode::dot_product_2, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "dp2_sat", .opcode = Opcode::dot_product_2, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "dp3", .opcode = Opcode::dot_product_3, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "dp3_sat", .opcode = Opcode::dot_product_3, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "dp4", .opcode = Opcode::dot_product_4, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "dp4_sat", .opcode = Opcode::dot_product_4, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "min", .opcode = Opcode::minimum, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "max", .opcode = Opcode::maximum, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "mul", .opcode = Opcode::multiply, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "mul_sat", .opcode = Opcode::multiply, .saturate = true, .scalar = false},
    BuiltinInstruction{.name = "pow", .opcode = Opcode::power, .saturate = false, .scalar = true},
    BuiltinInstruction{.name = "pow_sat", .opcode = Opcode::power, .saturate = true, .scalar = true},
};

constexpr std::array THREE_OPERAND_INSTRUCTIONS = {
    BuiltinInstruction{.name = "mad", .opcode = Opcode::multiply_add, .saturate = false, .scalar = false},
    BuiltinInstruction{.name = "mad_sat", .opcode = Opcode::multiply_add, .saturate = true, .scalar = false},
};

struct FragmentInstruction {
    char const* name;
    Opcode opcode;
    bool saturate;
    char const* unavailable;
};

constexpr std::array INTERPOLATION_INSTRUCTIONS = {
    FragmentInstruction{.name = "lrp", .opcode = Opcode::linear_interpolation, .saturate = false, .unavailable = "lrp function only available in fragment program"},
    FragmentInstruction{.name = "lrp_sat", .opcode = Opcode::linear_interpolation, .saturate = true, .unavailable = "lrp_sat function only available in fragment program"},
    FragmentInstruction{.name = "lerp", .opcode = Opcode::mix, .saturate = false, .unavailable = "lerp function only available in fragment program"},
    FragmentInstruction{.name = "lerp_sat", .opcode = Opcode::mix, .saturate = true, .unavailable = "lerp_sat function only available in fragment program"},
};

}

template <typename Instruction, std::size_t count>
Instruction const* ParserTools::find_instruction(std::array<Instruction, count> const& instructions, char const* name) {
    for (auto const& instruction : instructions) {
        if (std::strcmp(name, instruction.name) == 0) {
            return &instruction;
        }
    }
    return nullptr;
}

void ParserTools::compile_function_call(parser::ParserLocation const& location, parser::DestinationExpression const& destination,
                                        char const* const& function_name, parser::ArgumentList const& arguments) {
    auto* const function = cur_function.get();
    if (function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (arguments.overflow) {
        report_error(location, "Syntax error: too many arguments, up to %d arguments allowed", 16);
        return;
    }
    auto count = arguments.count;
    if (count >= 0x11) {
        record_error(location, "Internal error: too many parameters");
        return;
    }
    std::array<parser::SourceExpression const*, 16> argument_pointers{};
    for (std::int32_t index = 0; index < count; ++index) {
        argument_pointers[static_cast<std::size_t>(index)] = &arguments.arguments[static_cast<std::size_t>(index)];
    }
    CustomFunction const* found = nullptr;
    auto const* name = function_name;
    for (auto const& entry : custom_functions) {
        auto const* const candidate = entry.get();
        if (candidate == function) {
            record_error(location, "Internal error: recursion detected");
            found = nullptr;
            count = arguments.count;
            break;
        }
        if (std::strcmp(candidate->name, name) != 0) {
            continue;
        }
        found = candidate;
        if (count != static_cast<std::int32_t>(static_cast<std::uint32_t>(candidate->custom_function_params.size()))) {
            break;
        }
        if (!check_return_state(location, destination, false)) {
            return;
        }
        std::vector<PreFlightSubConst> constants;
        for (std::int32_t index = 0; index < arguments.count; ++index) {
            collect_expression_constant(location, constants, *argument_pointers[static_cast<std::size_t>(index)]);
        }
        allocate_extra_consts(constants);
        Statement statement(location, StatementKind::function_call, arguments.count);
        statement.opcode = Opcode::none;
        statement.saturate = false;
        statement.name = function_name;
        resolve_destination(location, destination, cur_function->return_type, &statement.destination);
        for (std::int32_t index = 0; index < arguments.count; ++index) {
            auto const position = static_cast<std::size_t>(index);
            auto const& argument = *argument_pointers[position];
            auto const detected = detect_expression_type(location, argument);
            ArgumentRequirement requirement{};
            if (!check_argument(location, candidate->custom_function_params[position], detected, argument, &requirement)) {
                return;
            }
            if (!resolve_source_operand(location, requirement, constants, *argument_pointers[position], &statement.operands[position])) {
                return;
            }
        }
        cur_function->statements.push_back(statement);
        return;
    }
    auto const fragment = is_fragment_program;
    auto const discard_result = destination.special == parser::DestinationSpecial::void_value;
    if (count == 0) {
        if (std::strcmp(function_name, "discard") != 0 || !fragment) {
            return;
        }
        if (!check_return_state(location, destination, true)) {
            return;
        }
        auto statement = call_statement(location, Opcode::discard, 0);
        resolve_destination(location, destination, cur_function->return_type, &statement.destination);
        cur_function->statements.push_back(statement);
        return;
    }
    if (count == 1) {
        if (auto const* instruction = find_instruction(ONE_OPERAND_INSTRUCTIONS, name)) {
            if (discard_result) {
                return;
            }
            compile_one_operand(location, instruction->opcode, destination, *argument_pointers[0], instruction->saturate, instruction->scalar);
            return;
        }
        if (std::strcmp(name, "kill") == 0 && fragment) {
            if (!check_return_state(location, destination, true)) {
                return;
            }
            std::vector<PreFlightSubConst> constants;
            collect_extra_consts(location, &constants, argument_pointers[0], nullptr, nullptr);
            auto statement = call_statement(location, Opcode::kill, 1);
            resolve_destination(location, destination, cur_function->return_type, &statement.destination);
            resolve_source_operand(location, requirement_with(ValueType::vector4), constants, *argument_pointers[0], &statement.operands[0]);
            if (statement.operands[0].sign != 0) {
                record_error(location, "kill: sign not allowed");
                return;
            }
            cur_function->statements.push_back(statement);
            return;
        }
    } else if (count == 2) {
        if (auto const* instruction = find_instruction(TWO_OPERAND_INSTRUCTIONS, name)) {
            if (discard_result) {
                return;
            }
            compile_two_operands(location, instruction->opcode, destination, *argument_pointers[0], *argument_pointers[1], instruction->saturate,
                                 instruction->scalar, instruction->scalar);
            return;
        }
        if (std::strcmp(name, "xpd") == 0) {
            if (!check_return_state(location, destination, false)) {
                return;
            }
            if (!check_cross_product_mask(location, destination)) {
                return;
            }
            std::vector<PreFlightSubConst> constants;
            collect_extra_consts(location, &constants, argument_pointers[0], argument_pointers[1], nullptr);
            auto statement = call_statement(location, Opcode::cross_product, 2);
            resolve_destination(location, destination, cur_function->return_type, &statement.destination);
            resolve_source_operand(location, requirement_with(ValueType::vector4), constants, *argument_pointers[0], &statement.operands[0]);
            resolve_source_operand(location, requirement_with(ValueType::vector4), constants, *argument_pointers[1], &statement.operands[1]);
            cur_function->statements.push_back(statement);
            return;
        }
        auto const texture = std::strcmp(name, "texture2D") == 0 || std::strcmp(name, "texture2DProj") == 0 || std::strcmp(name, "textureCube") == 0 ||
                             std::strcmp(name, "textureCubeLOD") == 0 || std::strcmp(name, "texture2DLOD") == 0 ||
                             std::strcmp(name, "texture2DFetch") == 0;
        if (texture && fragment) {
            compile_texture_lookup(location, destination, function_name, argument_pointers, 2);
            return;
        }
    } else if (count == 3) {
        if (std::strcmp(name, "cmp") == 0 && fragment) {
            if (discard_result) {
                return;
            }
            compile_three_operands(location, Opcode::compare, destination, *argument_pointers[0], *argument_pointers[1], *argument_pointers[2], 0, 0, 0, 0);
            return;
        }
        if (std::strcmp(name, "texture2DMS") == 0 && fragment) {
            compile_texture_lookup(location, destination, function_name, argument_pointers, 3);
            return;
        }
        if (auto const* instruction = find_instruction(THREE_OPERAND_INSTRUCTIONS, name)) {
            if (discard_result) {
                return;
            }
            compile_three_operands(location, instruction->opcode, destination, *argument_pointers[0], *argument_pointers[1], *argument_pointers[2],
                                   instruction->saturate, false, false, false);
            return;
        }
        if (auto const* instruction = find_instruction(INTERPOLATION_INSTRUCTIONS, name)) {
            if (!fragment) {
                record_error(location, instruction->unavailable);
                return;
            }
            if (discard_result) {
                return;
            }
            compile_three_operands(location, instruction->opcode, destination, *argument_pointers[0], *argument_pointers[1], *argument_pointers[2],
                                   instruction->saturate, false, false, false);
            return;
        }
    }
    if (found == nullptr) {
        report_error(location, "Syntax error: unknown function %s with %d parameter(s)", function_name, count);
        return;
    }
    report_error(location, "Syntax error: function %s requires %d parameter(s)", function_name, found->custom_function_params.size());
}

}
