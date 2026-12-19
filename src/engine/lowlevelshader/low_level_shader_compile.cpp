#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/local_frame.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"
#include "engine/lowlevelshader/pre_flight_sub_const.hpp"
#include "engine/lowlevelshader/resolved_register.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace engine::lowlevelshader {
namespace {
constexpr std::size_t UNKNOWN_OUTPUT = static_cast<std::size_t>(-1);
constexpr std::int32_t MAXIMUM_CALL_PARAMETERS = 16;

enum class RegisterSource : std::uint8_t {
    none = 0,
    temporary = 1,
    output = 2,
    depth_output = 3,
    parameter = 4,
    constant = 5,
    address = 6,
    attribute = 7,
    repeat_count = 8,
    loop_register = 9,
    ms_fetch = 10,
    sampler = 11,
};

struct SpecialRegister {
    char const* text;
    RegisterSource source;
};

constexpr std::array SPECIAL_REGISTERS = {
    SpecialRegister{.text = "$msfetch", .source = RegisterSource::ms_fetch},
    SpecialRegister{.text = "$repeatcount", .source = RegisterSource::repeat_count},
    SpecialRegister{.text = "$loopreg", .source = RegisterSource::loop_register},
    SpecialRegister{.text = "$void", .source = RegisterSource::none},
};

Instruction make_instruction() {
    Instruction instruction;
    for (auto& operand : instruction.in_registers) {
        operand.index = -1;
    }
    return instruction;
}

}

namespace {

struct FunctionCompiler {
    ParserTools& tools;
    CustomFunction const& function;
    char const* const* return_name;
    std::uint8_t return_type;
    std::uint8_t return_mask;
    std::int32_t argument_count;
    ResolvedRegister const* arguments;
    RegisterCounters* counters;
    LocalFrame frame;
    RegisterCounters accumulated;

    FunctionCompiler(ParserTools& owner, CustomFunction const& compiled, char const* const* name, std::uint8_t type, std::uint8_t mask,
                     std::int32_t count, ResolvedRegister const* values, RegisterCounters* registers)
        : tools(owner),
          function(compiled),
          return_name(name),
          return_type(type),
          return_mask(mask),
          argument_count(count),
          arguments(values),
          counters(registers),
          accumulated(*registers) {}

    static ResolvedRegister empty_resolved() {
        return {.name = empty_identifier(), .type = 0, .swizzle = {}};
    }

    void push(Instruction const& instruction) {
        tools.program->instructions.push_back(instruction);
    }

    bool resolve_operand(Operand const& operand, ResolvedRegister* result) {
        return tools.resolve_register(operand.location, operand.identifier, operand.swizzle, operand.indexed ? &operand.index : nullptr, function,
                                      frame, *counters, argument_count, arguments, result);
    }

    void fill_operands(Instruction& instruction, Statement const& statement) {
        auto const total = static_cast<std::int8_t>(statement.operand_count);
        instruction.set_operand_count(statement.operand_count);
        for (std::int32_t position = 0; position < total; ++position) {
            auto const& operand = statement.operands[static_cast<std::size_t>(position)];
            auto& destination = instruction.in_registers[static_cast<std::size_t>(position)];
            destination.load_operand(operand);
            tools.resolve_index_register(frame, *counters, &destination);
            auto resolved = empty_resolved();
            resolve_operand(operand, &resolved);
            destination.store_resolved(resolved);
        }
    }

    void emit_bare(Statement const& statement) {
        auto instruction = make_instruction();
        instruction.set_location(statement.location);
        instruction.opcode = statement.opcode;
        push(instruction);
    }

    void emit_repeat_begin(Statement const& statement) {
        auto instruction = make_instruction();
        instruction.set_location(statement.location);
        instruction.opcode = statement.opcode;
        instruction.set_operand_count(1);
        auto const& operand = statement.operands[0];
        auto& destination = instruction.in_registers[0];
        auto const repeat = std::strcmp(operand.identifier, "$repeatcount") == 0;
        destination.type = static_cast<RegisterType>(
            static_cast<std::uint8_t>(repeat ? RegisterSource::repeat_count : RegisterSource::loop_register));
        destination.index = operand.array_index;
        push(instruction);
    }

    void emit_comparison(Statement const& statement) {
        auto instruction = make_instruction();
        instruction.opcode = statement.opcode;
        instruction.set_location(statement.location);
        fill_operands(instruction, statement);
        push(instruction);
    }

    void emit_general(Statement const& statement) {
        auto instruction = make_instruction();
        instruction.set_location(statement.location);
        instruction.opcode = statement.opcode;
        instruction.saturate = statement.saturate;
        if (std::strcmp(statement.destination.identifier, "$return") == 0) {
            if (*return_name == empty_identifier()) {
                tools.record_error(statement.location, "Internal error: empty return register detected");
            } else {
                instruction.destination_type = static_cast<DestinationType>(return_type);
                instruction.destination.assign(*return_name);
                instruction.destination_mask = return_mask;
            }
        } else {
            auto resolved = empty_resolved();
            std::array<std::uint8_t, 4> const no_swizzle{};
            if (tools.resolve_register(statement.destination.location, statement.destination.identifier, no_swizzle, nullptr, function, frame,
                                       *counters, argument_count, arguments, &resolved)) {
                instruction.destination_mask = statement.destination.mask;
                instruction.destination.assign(resolved.name);
                instruction.destination_type = static_cast<DestinationType>(resolved.type);
            }
        }
        fill_operands(instruction, statement);
        push(instruction);
    }

    void compile_instruction(Statement const& statement) {
        auto const opcode = statement.opcode;
        auto const count = statement.operand_count;
        if (opcode == Opcode::repeat && count == 1) {
            emit_repeat_begin(statement);
            return;
        }
        if (opcode == Opcode::end_repeat && count == 0) {
            emit_bare(statement);
            return;
        }
        if (count == 2 && opcode >= Opcode::if_greater && opcode <= Opcode::if_not_equal) {
            emit_comparison(statement);
            return;
        }
        if (count == 0 && (opcode == Opcode::discard || opcode == Opcode::break_loop || opcode == Opcode::else_branch || opcode == Opcode::end_if)) {
            emit_bare(statement);
            return;
        }
        if (opcode == Opcode::none || count < 1) {
            tools.report_error(statement.location, "Internal error: unknown std instruction: instr=%d params=%d", static_cast<std::int32_t>(opcode),
                               count);
            return;
        }
        emit_general(statement);
    }

    bool compile_return(Statement const& statement) {
        if (statement.operand_count != 1) {
            tools.record_error({}, "Internal error: invalid num of params");
            return false;
        }
        if (*return_name == empty_identifier()) {
            tools.record_error({}, "return detected without function with return type");
            return false;
        }
        auto instruction = make_instruction();
        instruction.opcode = Opcode::move;
        instruction.set_operand_count(1);
        instruction.destination_type = static_cast<DestinationType>(return_type);
        instruction.destination.assign(*return_name);
        instruction.destination_mask = return_mask;
        auto const& operand = statement.operands[0];
        auto& destination = instruction.in_registers[0];
        destination.load_operand(operand);
        tools.resolve_index_register(frame, *counters, &destination);
        auto resolved = empty_resolved();
        resolve_operand(operand, &resolved);
        destination.store_resolved(resolved);
        push(instruction);
        return true;
    }

    CustomFunction const* find_callee(Statement const& statement) const {
        for (auto const& candidate : tools.custom_functions) {
            if (std::strcmp(candidate->name, statement.name) == 0 &&
                static_cast<std::uint32_t>(candidate->custom_function_params.size()) == static_cast<std::uint32_t>(statement.operand_count)) {
                return candidate.get();
            }
        }
        return nullptr;
    }

    bool compile_call(Statement const& statement) {
        auto const empty = empty_identifier();
        if (statement.name == empty) {
            tools.record_error(statement.location, "Internal error: invalid function call identifier");
            return false;
        }
        auto const* callee = find_callee(statement);
        if (callee == nullptr) {
            tools.report_error(statement.location, "Internal error: unknown function: %s with %d parameters", statement.name, statement.operand_count);
            return true;
        }
        char const* callee_return = empty;
        std::uint8_t callee_type = 0;
        std::uint8_t callee_mask = 0;
        if (statement.destination.identifier != empty) {
            if (std::strcmp(statement.destination.identifier, "$return") == 0) {
                callee_return = *return_name;
                callee_type = return_type;
                callee_mask = return_mask;
            } else {
                auto resolved = empty_resolved();
                std::array<std::uint8_t, 4> const no_swizzle{};
                if (tools.resolve_register(statement.destination.location, statement.destination.identifier, no_swizzle, nullptr, function, frame,
                                           *counters, argument_count, arguments, &resolved)) {
                    callee_return = resolved.name;
                    callee_type = resolved.type;
                    callee_mask = statement.destination.mask;
                }
            }
        }
        std::array<ResolvedRegister, MAXIMUM_CALL_PARAMETERS> call_arguments;
        call_arguments.fill(empty_resolved());
        auto const parameter_count = static_cast<std::int64_t>(callee->custom_function_params.size());
        if (parameter_count > MAXIMUM_CALL_PARAMETERS) {
            tools.record_error(statement.location, "Internal error: strange parameter count");
            return false;
        }
        for (std::int64_t position = 0; position < parameter_count; ++position) {
            if (!resolve_operand(statement.operands[static_cast<std::size_t>(position)], &call_arguments[static_cast<std::size_t>(position)])) {
                return false;
            }
        }
        RegisterCounters callee_counters = {
            .temporaries = frame.temporary_count + counters->temporaries,
            .addresses = frame.address_count + counters->addresses,
        };
        tools.compile_function(*callee, &callee_return, callee_type, callee_mask, static_cast<std::int32_t>(parameter_count), call_arguments.data(),
                               &callee_counters);
        accumulated.temporaries = std::max(accumulated.temporaries, callee_counters.temporaries);
        accumulated.addresses = std::max(accumulated.addresses, callee_counters.addresses);
        return true;
    }

    void declare(Statement const& statement, bool address) {
        frame.add_register(statement.name, address ? 1 : 0);
        accumulated.temporaries = std::max(accumulated.temporaries, frame.temporary_count + counters->temporaries);
        accumulated.addresses = std::max(accumulated.addresses, frame.address_count + counters->addresses);
    }

    bool pop_frame() {
        auto& registers = frame.local_regs;
        if (registers.empty()) {
            tools.record_error({}, "Internal error: invalid pop local frame");
            return false;
        }
        for (;;) {
            auto const kind = registers.back().kind;
            registers.pop_back();
            if (kind == LocalRegisterKind::frame) {
                return true;
            }
            if (kind == LocalRegisterKind::temporary) {
                --frame.temporary_count;
            } else if (kind == LocalRegisterKind::address) {
                --frame.address_count;
            }
            if (registers.empty()) {
                tools.record_error({}, "Internal error: invalid pop local frame");
                return false;
            }
        }
    }

    bool run() {
        for (auto const& statement : function.statements) {
            switch (statement.kind) {
            case StatementKind::instruction:
                compile_instruction(statement);
                break;
            case StatementKind::function_call:
                if (!compile_call(statement)) {
                    return false;
                }
                break;
            case StatementKind::function_return:
                if (!compile_return(statement)) {
                    return false;
                }
                break;
            case StatementKind::push_frame:
                frame.push_frame();
                break;
            case StatementKind::declare_temporary:
                declare(statement, false);
                break;
            case StatementKind::declare_address:
                declare(statement, true);
                break;
            case StatementKind::pop_frame:
                if (!pop_frame()) {
                    return false;
                }
                break;
            default:
                tools.record_error(statement.location, "Internal error: unknown instruction type");
                return false;
            }
        }
        return true;
    }
};

}

std::size_t LowLevelShaderProgram::find_output(char const* name) const {
    std::string_view const wanted(name);
    for (std::size_t position = 0; position < outputs.size(); ++position) {
        if (outputs[position].name == wanted) {
            return position;
        }
    }
    return UNKNOWN_OUTPUT;
}

void LowLevelShaderProgram::add_comment(char const* first, char const* second) {
    auto& instructions = this->instructions;
    instructions.push_back(make_instruction());
    auto& instruction = instructions.back();
    instruction.opcode = Opcode::comment;
    instruction.comment.assign(first);
    if (second != nullptr) {
        instruction.comment.append(second);
    }
}

bool ParserTools::resolve_register(parser::ParserLocation const& location, char const* const& identifier, std::array<std::uint8_t, 4> const& swizzle,
                                   parser::RegisterIndex const* index, CustomFunction const& function, LocalFrame const& frame, RegisterCounters counters,
                                   std::int32_t argument_count, ResolvedRegister const* arguments, ResolvedRegister* result) const {
    auto const* name = identifier;
    auto const empty = empty_identifier();
    if (name == empty) {
        report_error(location, "Internal error: Unexpected empty identifier");
        return false;
    }
    auto const resolved = [&](char const* resolved_name, RegisterSource source) {
        result->name = resolved_name;
        result->type = static_cast<std::uint8_t>(source);
        result->swizzle = swizzle;
        return true;
    };
    if (name[0] == '$') {
        for (auto const& special : SPECIAL_REGISTERS) {
            if (std::strcmp(name, special.text) == 0) {
                *result = {.name = empty, .type = static_cast<std::uint8_t>(special.source), .swizzle = {}};
                return true;
            }
        }
    }
    for (auto it = frame.local_regs.rbegin(); it != frame.local_regs.rend(); ++it) {
        if ((it->kind != LocalRegisterKind::address && it->kind != LocalRegisterKind::temporary) || std::strcmp(it->name, name) != 0) {
            continue;
        }
        auto const offset = static_cast<std::uint32_t>(it->index);
        if (it->kind == LocalRegisterKind::address) {
            return resolved(interned_name("$a%d", offset + counters.addresses), RegisterSource::address);
        }
        return resolved(interned_name("$t%d", offset + counters.temporaries), RegisterSource::temporary);
    }
    auto const& parameters = function.custom_function_params;
    for (std::size_t position = 0; position < parameters.size(); ++position) {
        if (std::strcmp(parameters[position].name, name) != 0 || static_cast<std::int64_t>(position) >= argument_count) {
            continue;
        }
        auto const& argument = arguments[position];
        result->name = argument.name;
        result->type = argument.type;
        result->swizzle = argument.composed_swizzle(swizzle);
        return true;
    }
    for (std::size_t position = 0; position < global_temps.size(); ++position) {
        if (std::strcmp(global_temps[position], name) == 0) {
            return resolved(interned_name("$t%d", static_cast<std::uint32_t>(position)), RegisterSource::temporary);
        }
    }
    for (std::size_t position = 0; position < global_address_regs.size(); ++position) {
        if (std::strcmp(global_address_regs[position], name) == 0) {
            return resolved(interned_name("$a%d", static_cast<std::uint32_t>(position)), RegisterSource::address);
        }
    }
    std::string_view const wanted(name);
    for (auto& parameter : program->parameters) {
        if (parameter.name != wanted) {
            continue;
        }
        resolved(parser->intern_identifier(parameter.name.c_str()), RegisterSource::parameter);
        auto const array_parameter = parameter.array_parameter;
        if (index != nullptr && !array_parameter) {
            report_error(location, "Index specified but it is not an array: %s", parameter.name.c_str());
        } else if (index == nullptr && array_parameter) {
            report_error(location, "No index specified for an array: %s", parameter.name.c_str());
        } else if (index != nullptr && (index->offset < 0 || index->offset >= parameter.count)) {
            log_at_level(LogLevel::notice)("Count: %s %d Array: %d ", parameter.name.c_str(), parameter.count, 1);
            log_at_level(LogLevel::notice)("Index: %d %s %s\n", index->offset, index->component, index->identifier);
            report_error(location, "Index out of bounds: %d", index->offset);
        }
        parameter.used = true;
        return true;
    }
    for (auto const& constant : program->constants) {
        if (constant.name == wanted) {
            return resolved(parser->intern_identifier(constant.name.c_str()), RegisterSource::constant);
        }
    }
    for (auto& attribute : program->attributes) {
        if (attribute.name == wanted) {
            resolved(parser->intern_identifier(attribute.name.c_str()), RegisterSource::attribute);
            attribute.used = true;
            return true;
        }
    }
    for (auto const& sampler : program->samplers) {
        if (sampler.name == wanted) {
            return resolved(parser->intern_identifier(sampler.name.c_str()), RegisterSource::sampler);
        }
    }
    for (auto const& output : program->outputs) {
        if (output.name == wanted) {
            return resolved(parser->intern_identifier(output.name.c_str()),
                            output.binding == ProgramOutputBinding::depth ? RegisterSource::depth_output : RegisterSource::output);
        }
    }
    report_error(location, "In function '%s': Register %s not found", function.name, name);
    return false;
}

bool ParserTools::check_instructions() {
    std::int32_t depth = 0;
    for (auto const& instruction : program->instructions) {
        auto const opcode = instruction.opcode;
        parser::ParserLocation location{.line = instruction.source_line, .source_index = instruction.source_index};
        if (instruction.destination_type == DestinationType::depth_output) {
            if (opcode != Opcode::move) {
                report_error(location, "Output to depth must be simple mov assignment");
                return false;
            }
            auto const& swizzle = instruction.in_registers[0].swizzle;
            if (swizzle[0] == 0 || swizzle[1] != swizzle[0] || swizzle[2] != swizzle[0] || swizzle[3] != swizzle[0]) {
                report_error(location, "Output to depth must use replicate swizzle");
                return false;
            }
            continue;
        }
        if (opcode == Opcode::repeat || (opcode >= Opcode::if_greater && opcode <= Opcode::if_not_equal)) {
            ++depth;
        } else if (opcode == Opcode::end_repeat || opcode == Opcode::end_if) {
            --depth;
        }
        auto const samples_texture = opcode == Opcode::texture_projected || opcode == Opcode::texture ||
                                     opcode == Opcode::texel_fetch_multisample || opcode == Opcode::texel_fetch;
        if (depth == 0 || !samples_texture) {
            continue;
        }
        auto const& coordinate = instruction.in_registers[1];
        auto const& sampler_register = instruction.in_registers[0];
        if (instruction.operand_count != 2 ||
            static_cast<std::uint8_t>(coordinate.type) != static_cast<std::uint8_t>(RegisterSource::temporary) ||
            static_cast<std::uint8_t>(sampler_register.type) != static_cast<std::uint8_t>(RegisterSource::sampler)) {
            continue;
        }
        auto const found = std::find_if(program->samplers.begin(), program->samplers.end(),
                                        [&](ProgramSampler const& sampler) { return sampler.name == sampler_register.identifier; });
        if (found != program->samplers.end() && found->level_zero) {
            continue;
        }
        report_error(location,
                     "tex/txp instruction from non-levelzero sampler ('%s') is not allowed with temporary as texcoord in nested block",
                     sampler_register.identifier.c_str());
        return false;
    }
    return true;
}

void ParserTools::initialize_outputs() {
    auto& target = *program;
    for (auto& output : target.outputs) {
        output.written_components = {};
    }
    for (auto const& instruction : target.instructions) {
        auto const position = target.find_output(instruction.destination.c_str());
        if (position == UNKNOWN_OUTPUT) {
            continue;
        }
        auto& written = target.outputs[position].written_components;
        auto const mask = instruction.destination_mask;
        for (std::size_t component = 0; component < written.size(); ++component) {
            if (mask == 0 || (mask >> component & 1) != 0) {
                written[component] = 1;
            }
        }
    }
    auto first = true;
    for (std::size_t position = 0; position < target.outputs.size(); ++position) {
        auto& written = target.outputs[position].written_components;
        if (written[0] != 0 && written[1] != 0 && written[2] != 0 && written[3] != 0) {
            continue;
        }
        if (first) {
            target.add_comment("Init uninitialized components to zero...", nullptr);
        }
        auto instruction = make_instruction();
        instruction.opcode = Opcode::move;
        instruction.set_operand_count(1);
        instruction.destination.assign(target.outputs[position].name);
        std::uint8_t mask = 0;
        for (std::size_t component = 0; component < written.size(); ++component) {
            if (written[component] == 0) {
                mask = static_cast<std::uint8_t>(mask | 1 << component);
                written[component] = 1;
            }
        }
        instruction.destination_mask = mask;
        auto& source = instruction.in_registers[0];
        auto zero_component = std::uint8_t{0};
        ProgramConstant const* zero_constant = nullptr;
        for (auto const& constant : target.constants) {
            for (std::size_t component = 0; component < constant.values.size() && zero_component == 0; ++component) {
                if (constant.values[component] == 0.0f) {
                    zero_component = static_cast<std::uint8_t>(component + 1);
                }
            }
            if (zero_component != 0) {
                zero_constant = &constant;
                break;
            }
        }
        if (zero_constant != nullptr) {
            source.identifier.assign(zero_constant->name);
            source.type = static_cast<RegisterType>(static_cast<std::uint8_t>(RegisterSource::constant));
            source.swizzle = {zero_component, zero_component, zero_component, zero_component};
        } else {
            parser::ConstantVector const zero(0.0f);
            std::vector<PreFlightSubConst> constants;
            add_pre_flight_constant(&constants, zero);
            allocate_extra_consts(constants);
            char const* identifier = empty_identifier();
            std::array<std::uint8_t, 4> const no_swizzle{};
            find_extra_const(constants, zero, no_swizzle, &identifier, &source.swizzle);
            source.identifier.assign(identifier);
        }
        target.instructions.push_back(instruction);
        first = false;
    }
}

bool ParserTools::compile_function(CustomFunction const& function, char const* const* return_name, std::uint8_t return_type, std::uint8_t return_mask,
                                   std::int32_t argument_count, ResolvedRegister const* arguments, RegisterCounters* counters) {
    program->add_comment(function.name, "...");
    FunctionCompiler compiler(*this, function, return_name, return_type, return_mask, argument_count, arguments, counters);
    if (!compiler.run()) {
        return false;
    }
    program->add_comment("...", function.name);
    *counters = compiler.accumulated;
    return !parser->has_error;
}

}
