#include "engine/lowlevelshader/parser_tools.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/local_frame.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/low_level_shader_scanner.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/pre_flight_sub_const.hpp"
#include "engine/lowlevelshader/resolved_register.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::lowlevelshader {
namespace {
ArgumentRequirement argument_requirement(DetectedType const& detected) {
    return {.name = nullptr,
            .type = detected.description.type,
            .readable = detected.description.readable,
            .writable = detected.description.writable,
            .sampler_flag = detected.description.sampler_flag};
}
}

ArgumentRequirement ParserTools::requirement_with(ValueType type) {
    return {.name = nullptr, .type = type, .readable = true, .writable = false, .sampler_flag = false};
}

Statement ParserTools::call_statement(parser::ParserLocation const& location, Opcode opcode, std::int32_t operand_count) {
    Statement statement(location, StatementKind::instruction, operand_count);
    statement.opcode = opcode;
    statement.saturate = false;
    statement.name = empty_identifier();
    return statement;
}

void ParserTools::compile_texture_lookup(parser::ParserLocation const& location, parser::DestinationExpression const& destination,
                                         char const* const& function_name, std::array<parser::SourceExpression const*, 16> const& arguments,
                                         std::int32_t argument_count) {
    if (!check_return_state(location, destination, false)) {
        return;
    }
    auto const* name = function_name;
    std::vector<PreFlightSubConst> constants;
    collect_extra_consts(location, &constants, arguments[1], nullptr, nullptr);
    auto const detected = detect_expression_type(location, *arguments[0]);
    auto const type = detected.description.type;
    auto opcode = Opcode::none;
    char const* incompatible = nullptr;
    auto accepted = false;
    if (argument_count == 3) {
        accepted = type == ValueType::sampler_2d_ms;
        opcode = Opcode::texel_fetch_multisample;
        incompatible = "texture2DMS instruction acccesses incompatible sampler";
    } else if (std::strcmp(name, "texture2D") == 0 || std::strcmp(name, "texture2DProj") == 0) {
        accepted = type == ValueType::sampler_2d || type == ValueType::sampler_shadow;
        opcode = std::strcmp(name, "texture2DProj") != 0 ? Opcode::texture : Opcode::texture_projected;
    } else if (std::strcmp(name, "textureCube") == 0) {
        accepted = type == ValueType::sampler_cube;
        opcode = Opcode::texture;
        incompatible = "textureCube instruction acccesses incompatible sampler";
    } else if (std::strcmp(name, "textureCubeLOD") == 0) {
        accepted = type == ValueType::sampler_cube;
        opcode = Opcode::texture_level;
        incompatible = "textureCubeLOD instruction acccesses incompatible sampler";
    } else if (std::strcmp(name, "texture2DLOD") == 0) {
        accepted = type == ValueType::sampler_2d;
        opcode = Opcode::texture_level;
        incompatible = "texture2DLOD instruction acccesses incompatible sampler";
    } else {
        accepted = type == ValueType::sampler_2d;
        opcode = Opcode::texel_fetch;
        incompatible = "texture2DFetch instruction acccesses incompatible sampler";
    }
    if (!accepted) {
        if (incompatible == nullptr) {
            report_error(location, type != ValueType::none ? "%s instruction acccesses incompatible sampler" : "%s instruction acccesses unknown sampler",
                         function_name);
        } else {
            record_error(location, incompatible);
        }
        return;
    }
    auto statement = call_statement(location, opcode, argument_count);
    resolve_destination(location, destination, cur_function->return_type, &statement.destination);
    resolve_source_operand(location, argument_requirement(detected), constants, *arguments[0], &statement.operands[0]);
    resolve_source_operand(location, requirement_with(ValueType::vector4), constants, *arguments[1], &statement.operands[1]);
    if (argument_count == 3) {
        resolve_source_operand(location, requirement_with(ValueType::ms_fetch), constants, *arguments[2], &statement.operands[2]);
    }
    if (opcode == Opcode::texel_fetch || opcode == Opcode::texel_fetch_multisample) {
        statement.operands[0].log_empty("0 is empty");
        statement.operands[1].log_empty("1 is empty");
    }
    if (opcode == Opcode::texel_fetch_multisample) {
        statement.operands[2].log_empty("2 is empty");
    }
    cur_function->statements.push_back(statement);
}

namespace {
constexpr std::size_t MAXIMUM_REGISTER_COUNT = 0x7ffffffe;
}

std::array<char, ParserTools::NAME_BUFFER_SIZE> ParserTools::format_name(char const* format, std::uint32_t number) {
    std::array<char, NAME_BUFFER_SIZE> text{};
    std::snprintf(text.data(), text.size(), format, static_cast<std::int32_t>(number));
    return text;
}

void ParserTools::append_register_names(std::vector<std::string>& names, char const* format, std::uint32_t count) {
    names.reserve(count);
    for (std::uint32_t number = 0; number < count; ++number) {
        names.emplace_back(format_name(format, number).data());
    }
    ASSERT(names.size() < MAXIMUM_REGISTER_COUNT);
}

char const* ParserTools::interned_name(char const* format, std::uint32_t number) const {
    return parser->intern_identifier(format_name(format, number).data());
}

void ParserTools::append_constants(std::size_t from, std::size_t to) {
    for (auto position = from; position < to; ++position) {
        auto& constants = program->constants;
        constants.emplace_back();
        auto& constant = constants.back();
        constant.name.assign(format_name("$c%d", static_cast<std::uint32_t>(position)).data());
        constant.values = extra_consts[position].values;
    }
}

void ParserTools::resolve_index_register(LocalFrame const& frame, RegisterCounters counters, Register* operand) const {
    if (!operand->indexed || operand->index_identifier.empty()) {
        return;
    }
    auto const wanted = operand->index_identifier;
    for (auto it = frame.local_regs.rbegin(); it != frame.local_regs.rend(); ++it) {
        if (it->kind == LocalRegisterKind::address && wanted == it->name) {
            operand->index_identifier.assign(format_name("$a%d", static_cast<std::uint32_t>(it->index) + counters.addresses).data());
            return;
        }
        if (it->kind == LocalRegisterKind::temporary && wanted == it->name) {
            break;
        }
    }
    for (std::size_t position = 0; position < global_address_regs.size(); ++position) {
        if (wanted == global_address_regs[position]) {
            operand->index_identifier.assign(format_name("$a%d", static_cast<std::uint32_t>(position)).data());
            return;
        }
    }
    report_error({}, "Error: unknown address register: %s", wanted.c_str());
}

void ParserTools::compile_program() {
    auto const initial_constants = extra_consts.size();
    append_constants(0, initial_constants);
    CustomFunction const* main_function = nullptr;
    for (auto const& candidate : custom_functions) {
        if (std::strcmp(candidate->name, "main") == 0) {
            main_function = candidate.get();
            break;
        }
    }
    if (main_function == nullptr) {
        record_error({}, "No main function defined");
        return;
    }
    if (main_function->return_type != ValueType::void_value) {
        record_error({}, "Main function must not have return type");
        return;
    }
    RegisterCounters counters = {
        .temporaries = static_cast<std::uint32_t>(global_temps.size()),
        .addresses = static_cast<std::uint32_t>(global_address_regs.size()),
    };
    char const* return_name = empty_identifier();
    if (!compile_function(*main_function, &return_name, 0, 0, 0, nullptr, &counters)) {
        return;
    }
    initialize_outputs();
    append_constants(initial_constants, extra_consts.size());
    check_instructions();
    append_register_names(program->temporaries, "$t%d", counters.temporaries);
    append_register_names(program->address_registers, "$a%d", counters.addresses);
    auto& parameters = program->parameters;
    for (auto position = parameters.size(); position > 0; --position) {
        if (!parameters[position - 1].used) {
            parameters.erase(parameters.begin() + static_cast<std::ptrdiff_t>(position - 1));
        }
    }
}

void ParserTools::declare_global_variable(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if ((declaration.trailing_qualifiers | declaration.leading_qualifiers) != parser::ParameterQualifier{}) {
        report_error(location, "type flags not allowed for variable declaration");
        return;
    }
    char const* name = declaration.name;
    auto const type = declaration.type;
    if (is_identifier_declared(location, name)) {
        return;
    }
    if (type == ValueType::vector4) {
        ASSERT(global_temps.size() < std::size_t{INT32_MAX - 1});
        global_temps.push_back(name);
        return;
    }
    if (type == ValueType::address) {
        if (is_fragment_program) {
            record_error(location, "Address registers not supported in fragment programs");
            return;
        }
        ASSERT(global_address_regs.size() < std::size_t{INT32_MAX - 1});
        global_address_regs.push_back(name);
        return;
    }
    report_error(location, "type %s not allowed for variable", value_type_name(type));
}

void ParserTools::declare_global_const(parser::ParserLocation const& location, char const* const& name, double value) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    global_consts.push_back({.name = empty_identifier(), .value = 0});
    global_consts.back().name = name;
    global_consts.back().value = value;
}

void ParserTools::declare_global_constant_vector(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration,
                                                 parser::ConstantVector const& constant) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, declaration.name)) {
        return;
    }
    if (declaration.type != ValueType::vector4) {
        record_error(location, "type must be vec4");
        return;
    }
    if (declaration.leading_qualifiers != parser::ParameterQualifier::constant || declaration.trailing_qualifiers != parser::ParameterQualifier{}) {
        record_error(location, "only 'const' allowed");
        return;
    }
    program->constants.emplace_back();
    auto& entry = program->constants.back();
    entry.name = declaration.name;
    entry.values = constant.scalar ? std::array<float, 4>{constant.values[0], constant.values[0], constant.values[0], constant.values[0]} : constant.values;
}

void ParserTools::declare_output(parser::ParserLocation const& location, char const* const& name, parser::OutputBinding const& binding) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    ProgramOutput output;
    auto const* empty = empty_identifier();
    auto const& parts = binding.parts;
    auto known = false;
    if (parts[3] == empty && std::strcmp(parts[0], "result") == 0) {
        auto const* kind = parts[1];
        auto const qualified = binding.no_perspective || binding.centroid;
        if (std::strcmp(kind, "color") == 0) {
            if (binding.indexed) {
                if (parts[2] == empty && is_fragment_program) {
                    output.binding = ProgramOutputBinding::color;
                    output.index = binding.index;
                    known = !qualified;
                }
            } else if (parts[2] == empty || !is_vertex_program || std::strcmp(parts[2], "primary") == 0) {
                output.binding = ProgramOutputBinding::color;
                output.index = 0;
                known = !qualified;
            } else if (std::strcmp(parts[2], "secondary") == 0) {
                output.binding = ProgramOutputBinding::color;
                output.index = 1;
                known = !qualified;
            }
        } else if (std::strcmp(kind, "position") == 0) {
            if (!binding.indexed && parts[2] == empty && is_vertex_program) {
                output.binding = ProgramOutputBinding::position;
                known = !qualified;
            }
        } else if (std::strcmp(kind, "texcoord") == 0) {
            output.no_perspective = binding.no_perspective;
            output.centroid = binding.centroid;
            if (parts[2] == empty && is_vertex_program) {
                if (binding.indexed) {
                    output.index = binding.index;
                }
                output.binding = ProgramOutputBinding::texture_coordinate;
                known = true;
            }
        } else if (std::strcmp(kind, "depth") == 0) {
            if (!binding.indexed && parts[2] == empty && is_fragment_program) {
                output.binding = ProgramOutputBinding::depth;
                known = !qualified;
            }
        }
    }
    if (!known) {
        std::string text;
        if (binding.centroid) {
            text.append("centroid ");
        }
        if (binding.no_perspective) {
            text.append("noperspective ");
        }
        text.append(parts[0]);
        if (parts[1] != empty) {
            text.push_back('.');
            text.append(parts[1]);
        }
        if (binding.indexed) {
            char index_text[200];
            std::snprintf(index_text, sizeof(index_text), "[%d]", binding.index);
            text.append(index_text);
        }
        if (parts[2] != empty) {
            text.push_back('.');
            text.append(parts[2]);
        }
        if (parts[3] != empty) {
            text.push_back('.');
            text.append(parts[3]);
        }
        report_error(location, "Unknown output: %s", text.c_str());
        return;
    }
    for (auto const& existing : program->outputs) {
        if (existing.binding == output.binding && existing.index == output.index) {
            report_error(location, "%s: This output was already specified", name);
            return;
        }
    }
    output.name.assign(name);
    program->outputs.push_back(output);
}

void ParserTools::push_block_frame(parser::ParserLocation const& location) {
    if (cur_function == nullptr || local_frame == nullptr) {
        record_error(location, "Internal error");
        return;
    }
    local_frame->push_frame();
    Statement statement(location, StatementKind::push_frame, 0);
    statement.opcode = Opcode::none;
    statement.saturate = false;
    cur_function->statements.push_back(statement);
}

void ParserTools::pop_block_frame(parser::ParserLocation const& location) {
    if (cur_function == nullptr || local_frame == nullptr) {
        record_error(location, "Internal error");
        return;
    }
    auto& registers = local_frame->local_regs;
    while (!registers.empty()) {
        auto const kind = registers.back().kind;
        if (kind == LocalRegisterKind::temporary) {
            --local_frame->temporary_count;
        } else if (kind == LocalRegisterKind::address) {
            --local_frame->address_count;
        } else if (kind == LocalRegisterKind::frame) {
            registers.pop_back();
            Statement statement(location, StatementKind::pop_frame, 0);
            statement.opcode = Opcode::none;
            statement.saturate = false;
            cur_function->statements.push_back(statement);
            return;
        }
        registers.pop_back();
    }
    record_error(location, "Internal error: invalid pop frame");
}

void ParserTools::declare_local_variable(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration) {
    if (cur_function == nullptr || local_frame == nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if ((declaration.trailing_qualifiers | declaration.leading_qualifiers) != parser::ParameterQualifier{}) {
        report_error(location, "type flags not allowed for variable declaration");
        return;
    }
    char const* name = declaration.name;
    auto const type = declaration.type;
    if (is_identifier_declared(location, name)) {
        return;
    }
    auto kind = StatementKind::declare_temporary;
    if (type == ValueType::vector4) {
        local_frame->add_register(name, 0);
    } else if (type == ValueType::address) {
        if (is_fragment_program) {
            record_error(location, "Address registers not supported in fragment programs");
            return;
        }
        local_frame->add_register(name, 1);
        kind = StatementKind::declare_address;
    } else {
        report_error(location, "type %s not allowed for variable", value_type_name(type));
        return;
    }
    Statement statement(location, kind, 0);
    statement.opcode = Opcode::none;
    statement.saturate = false;
    statement.name = name;
    cur_function->statements.push_back(statement);
}

void ParserTools::declare_local_const(parser::ParserLocation const& location, char const* const& name, double value) {
    if (cur_function == nullptr || local_frame == nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    local_frame->add_constant(name, value);
}

void ParserTools::describe_binding(bool braces, parser::ParameterBinding const& binding, std::string& text) const {
    auto const* empty = empty_identifier();
    auto const& parts = binding.parts;
    auto append_number = [&](char const* format, std::int32_t value) {
        char number[100];
        std::snprintf(number, sizeof(number), format, value);
        text.append(number);
    };
    auto append_range = [&](parser::BindingRange const& range, bool bracket_in_format) {
        if (!range.indexed) {
            return;
        }
        if (bracket_in_format) {
            append_number("[%d", range.first);
        } else {
            text.push_back('[');
            append_number("%d", range.first);
        }
        if (range.ranged) {
            append_number("..%d", range.last);
        }
        text.push_back(']');
    };
    text.clear();
    if (braces) {
        text.push_back('{');
    }
    if (parts[0] != empty) {
        text.append(parts[0]);
        if (parts[1] != empty) {
            text.push_back('.');
            text.append(parts[1]);
            append_range(binding.ranges[0], false);
            if (parts[2] != empty) {
                text.push_back('.');
                text.append(parts[2]);
                append_range(binding.ranges[1], true);
                if (parts[3] != empty) {
                    text.push_back('.');
                    text.append(parts[3]);
                    append_range(binding.ranges[2], false);
                    if (parts[4] != empty) {
                        text.push_back('.');
                        text.append(parts[4]);
                        append_range(binding.ranges[3], false);
                    }
                }
            }
        }
    }
    if (braces) {
        text.push_back('}');
    }
}

void ParserTools::declare_function_parameter(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration) {
    if (cur_function == nullptr) {
        record_error(location, "Internal error");
        return;
    }
    auto const type = declaration.type;
    char const* name = declaration.name;
    auto const leading = declaration.leading_qualifiers;
    auto const trailing = declaration.trailing_qualifiers;
    if ((trailing & leading) != parser::ParameterQualifier{}) {
        record_error(location, "Multiple identical parameter types");
        return;
    }
    auto const qualifiers = trailing | leading;
    if (has_flag(qualifiers, parser::ParameterQualifier::constant) && has_flag(qualifiers, parser::ParameterQualifier::out)) {
        record_error(location, "Out parameters cannot be const");
        return;
    }
    auto const direction_mask = parser::ParameterQualifier::constant | parser::ParameterQualifier::in | parser::ParameterQualifier::out;
    if ((qualifiers & direction_mask) == parser::ParameterQualifier::in) {
        record_error(location, "In parameters that are not const are not supported right now");
        return;
    }
    if (type == ValueType::sampler_2d && has_flag(qualifiers, parser::ParameterQualifier::out)) {
        record_error(location, "out,inout cannot be specified for sampler type");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    auto const parameter_type_allowed =
        type == ValueType::vector4 || type == ValueType::scalar || (type >= ValueType::sampler_2d && type <= ValueType::sampler_2d_ms);
    if (!parameter_type_allowed) {
        record_error(location, "type not allowed for function parameter");
        return;
    }
    ASSERT(cur_function->custom_function_params.size() < std::size_t{INT32_MAX - 1});
    cur_function->custom_function_params.push_back({.name = empty_identifier()});
    auto& parameter = cur_function->custom_function_params.back();
    parameter.name = name;
    parameter.type = type;
    auto const directed = has_flag(qualifiers, parser::ParameterQualifier::in) || has_flag(qualifiers, parser::ParameterQualifier::out);
    parameter.qualifiers = directed ? qualifiers : qualifiers | parser::ParameterQualifier::in;
}

void ParserTools::begin_function(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration) {
    if ((declaration.trailing_qualifiers | declaration.leading_qualifiers) != parser::ParameterQualifier{}) {
        record_error(location, "type flags not allowed");
        return;
    }
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    auto const type = declaration.type;
    char const* name = declaration.name;
    if (is_identifier_declared(location, name)) {
        return;
    }
    if (type != ValueType::void_value && type != ValueType::vector4) {
        record_error(location, "type not allowed for function result");
        return;
    }
    cur_function = std::make_unique<CustomFunction>();
    cur_function->name = name;
    cur_function->return_type = type;
    cur_function->has_return = false;
    local_frame = std::make_unique<LocalFrame>();
}

void ParserTools::end_function() {
    auto* function = cur_function.get();
    if (function == nullptr) {
        return;
    }
    if (function->return_type == ValueType::void_value || function->has_return) {
        custom_functions.push_back(std::move(cur_function));
        ASSERT(cur_function == nullptr);
    } else {
        report_error(parser::ParserLocation{}, "Function %s requires return", function->name);
        cur_function.reset();
    }
    local_frame.reset();
}

void ParserTools::declare_sampler(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration, char const* const& binding,
                                  std::int32_t index) {
    auto type = static_cast<std::uint8_t>(declaration.type);
    auto const leading = declaration.leading_qualifiers;
    auto const trailing = declaration.trailing_qualifiers;
    char const* name = declaration.name;
    auto unit = index;
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (!is_fragment_program) {
        record_error(location, "Unsupported binding: sampler2D");
        return;
    }
    auto const* binding_name = binding;
    auto const texture = std::strcmp(binding_name, "texture");
    if (index < 0 || texture != 0) {
        report_error(location, "unknown sampler: %s[%d] in line", binding_name, index);
        return;
    }
    if ((trailing & leading) != parser::ParameterQualifier{}) {
        record_error(location, "multiple same type flags");
        return;
    }
    for (auto const& sampler : program->samplers) {
        if (sampler.unit == index) {
            report_error(location, "Sampler texture[%d] already declared", index);
            return;
        }
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    if (declaration.type < ValueType::sampler_2d || declaration.type > ValueType::sampler_2d_ms) {
        record_error(location, "syntax error, sampler type expected");
        return;
    }
    auto const qualifiers = trailing | leading;
    if ((qualifiers & ~parser::ParameterQualifier::level_zero) != parser::ParameterQualifier{}) {
        record_error(location, "type flag not allowed for sampler type");
        return;
    }
    auto const level_zero = has_flag(qualifiers, parser::ParameterQualifier::level_zero);
    program->samplers.push_back(ProgramSampler{.name = name, .unit = unit, .type = type, .level_zero = level_zero});
}

void ParserTools::declare_attribute(parser::ParserLocation const& location, char const* const& name, parser::AttributeBinding const& binding) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    ProgramAttribute attribute;
    auto const* empty = empty_identifier();
    auto const& parts = binding.parts;
    auto known = false;
    if (std::strcmp(parts[0], "vertex") == 0) {
        auto const* kind = parts[1];
        auto const disallowed = !is_vertex_program || binding.no_perspective || binding.centroid;
        auto binding_kind = ProgramAttributeBinding::none;
        if (std::strcmp(kind, "position") == 0) {
            if (parts[2] == empty && !binding.indexed) {
                binding_kind = ProgramAttributeBinding::vertex_position;
            }
        } else if (std::strcmp(kind, "normal") == 0) {
            if (parts[2] == empty && !binding.indexed) {
                binding_kind = ProgramAttributeBinding::vertex_normal;
            }
        } else if (std::strcmp(kind, "color") == 0) {
            if (!binding.indexed) {
                if (parts[2] == empty || std::strcmp(parts[2], "primary") == 0) {
                    binding_kind = ProgramAttributeBinding::vertex_primary_color;
                } else if (std::strcmp(parts[2], "secondary") == 0) {
                    binding_kind = ProgramAttributeBinding::vertex_secondary_color;
                }
            }
        } else if (std::strcmp(parts[1], "texcoord") == 0) {
            if (binding.indexed && parts[2] == empty) {
                binding_kind = ProgramAttributeBinding::vertex_texture_coordinate;
                attribute.index = binding.index;
            }
        } else if (std::strcmp(parts[1], "attrib") == 0 && binding.indexed && parts[2] == empty) {
            binding_kind = ProgramAttributeBinding::vertex_attribute;
            attribute.index = binding.index;
        }
        if (binding_kind != ProgramAttributeBinding::none) {
            attribute.binding = binding_kind;
            known = !disallowed;
        }
    } else if (std::strcmp(parts[0], "fragment") == 0) {
        if (binding.no_perspective) {
            attribute.no_perspective = true;
        }
        if (binding.centroid) {
            attribute.centroid = true;
        }
        auto const fragment = is_fragment_program;
        if (std::strcmp(parts[1], "color") == 0) {
            if (!binding.indexed) {
                auto binding_kind = ProgramAttributeBinding::none;
                if (parts[2] == empty || std::strcmp(parts[2], "primary") == 0) {
                    binding_kind = ProgramAttributeBinding::fragment_primary_color;
                } else if (std::strcmp(parts[2], "secondary") == 0) {
                    binding_kind = ProgramAttributeBinding::fragment_secondary_color;
                }
                if (binding_kind != ProgramAttributeBinding::none) {
                    attribute.binding = binding_kind;
                    known = fragment;
                }
            }
        } else if (std::strcmp(parts[1], "texcoord") == 0) {
            if (binding.indexed && parts[2] == empty) {
                attribute.binding = ProgramAttributeBinding::fragment_texture_coordinate;
                attribute.index = binding.index;
                known = fragment;
            }
        } else if (std::strcmp(parts[1], "position") == 0 && parts[2] == empty && !binding.indexed) {
            attribute.binding = ProgramAttributeBinding::fragment_position;
            known = fragment;
        }
    }
    if (!known) {
        std::string text;
        text.append(parts[0]);
        if (parts[1] != empty) {
            text.push_back('.');
            text.append(parts[1]);
            if (parts[2] != empty) {
                text.push_back('.');
                text.append(parts[2]);
            }
        }
        if (binding.indexed) {
            char index_text[0x100];
            std::snprintf(index_text, sizeof(index_text), "[%d]", binding.index);
            text.append(index_text);
        }
        report_error(location, "Unknown attrib: %s", text.c_str());
        return;
    }
    for (auto const& existing : program->attributes) {
        if (existing.binding == attribute.binding && existing.index == attribute.index) {
            report_error(location, "%s: This attrib was already specified", name);
            return;
        }
    }
    attribute.name.assign(name);
    program->attributes.push_back(attribute);
}

namespace {
bool is_scalar_swizzle(std::array<std::uint8_t, 4> const& swizzle) {
    return swizzle[0] == swizzle[3] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[1] && swizzle[0] != 0;
}

DetectedType detected(ValueType type, bool readable, bool writable) {
    return {.value = 0, .description = {.type = type, .readable = readable, .writable = writable}};
}

ValueType vector_or_scalar(bool scalar) {
    return scalar ? ValueType::scalar : ValueType::vector4;
}

ValueType address_or_invalid(bool scalar) {
    return scalar ? ValueType::invalid : ValueType::address;
}
}

void ParserTools::record_error(parser::ParserLocation const& location, char const* message) const {
    auto copied_location = location;
    parser->record_error(&copied_location, message);
}

bool ParserTools::is_identifier_declared(parser::ParserLocation const& location, char const* const& name) const {
    auto const* function = cur_function.get();
    auto const* identifier = name;
    auto declared = [&] {
        report_error(location, "identifier already declared '%s'", name);
        return true;
    };
    if (identifier != empty_identifier() && identifier[0] == '_') {
        record_error(location, "Identifiers beginning with underscore are reserved");
        return false;
    }
    if (local_frame != nullptr) {
        auto const& registers = local_frame->local_regs;
        for (auto entry = registers.rbegin(); entry != registers.rend() && entry->kind != LocalRegisterKind::frame; ++entry) {
            if (std::strcmp(entry->name, identifier) == 0) {
                return declared();
            }
        }
    }
    if (function != nullptr) {
        for (auto const& parameter : function->custom_function_params) {
            if (std::strcmp(parameter.name, identifier) == 0) {
                return declared();
            }
        }
    } else {
        for (auto const* temporary : global_temps) {
            if (std::strcmp(temporary, identifier) == 0) {
                return declared();
            }
        }
        for (auto const* address : global_address_regs) {
            if (std::strcmp(address, identifier) == 0) {
                return declared();
            }
        }
        for (auto const& constant : global_consts) {
            if (std::strcmp(constant.name, identifier) == 0) {
                return declared();
            }
        }
        for (auto const& parameter : program->parameters) {
            if (parameter.name == identifier) {
                return declared();
            }
        }
        for (auto const& constant : program->constants) {
            if (constant.name == identifier) {
                return declared();
            }
        }
        for (auto const& attribute : program->attributes) {
            if (attribute.name == name) {
                return declared();
            }
        }
        for (auto const& output : program->outputs) {
            if (output.name == name) {
                return declared();
            }
        }
        for (auto const& sampler : program->samplers) {
            if (sampler.name == name) {
                return declared();
            }
        }
        for (auto const& custom_function : custom_functions) {
            if (std::strcmp(custom_function->name, name) == 0) {
                return declared();
            }
        }
    }
    if (cur_function != nullptr && std::strcmp(cur_function->name, name) == 0) {
        return declared();
    }
    return false;
}

DetectedType ParserTools::detect_type(parser::ParserLocation const& location, char const* const& identifier,
                                      std::array<std::uint8_t, 4> const& swizzle) const {
    if (cur_function != nullptr && local_frame != nullptr) {
        auto const& registers = local_frame->local_regs;
        for (auto entry = registers.rbegin(); entry != registers.rend(); ++entry) {
            if (entry->kind == LocalRegisterKind::constant) {
                if (std::strcmp(entry->name, identifier) == 0) {
                    return {.value = entry->value, .description = {.type = ValueType::constant_expression, .readable = true}};
                }
            } else if (entry->kind == LocalRegisterKind::address) {
                if (std::strcmp(entry->name, identifier) == 0) {
                    return detected(address_or_invalid(is_scalar_swizzle(swizzle)), true, true);
                }
            } else if (entry->kind == LocalRegisterKind::temporary) {
                if (std::strcmp(entry->name, identifier) == 0) {
                    return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), true, true);
                }
            }
        }
        for (auto const& parameter : cur_function->custom_function_params) {
            if (std::strcmp(parameter.name, identifier) != 0) {
                continue;
            }
            auto const readable = has_flag(parameter.qualifiers, parser::ParameterQualifier::in);
            auto const writable = has_flag(parameter.qualifiers, parser::ParameterQualifier::out);
            char const* type_name = invalid_value_type_name();
            switch (parameter.type) {
            case ValueType::vector4:
                return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), readable, writable);
            case ValueType::scalar:
                if (swizzle[0] != 0) {
                    report_error(location, "float must not have swizzle: %s", identifier);
                }
                return detected(ValueType::scalar, readable, writable);
            case ValueType::sampler_2d:
            case ValueType::sampler_cube:
            case ValueType::sampler_shadow:
            case ValueType::sampler_2d_ms: {
                auto const result = DetectedType{
                    .value = 0,
                    .description = {.type = parameter.type, .readable = true, .sampler_flag = has_flag(parameter.qualifiers, parser::ParameterQualifier::level_zero)}};
                if (has_flag(parameter.qualifiers, parser::ParameterQualifier::out)) {
                    report_error(location, "samplers cannot be out parameters: %s", identifier);
                }
                return result;
            }
            case ValueType::void_value:
            case ValueType::address:
            case ValueType::invalid:
            case ValueType::constant_expression:
            case ValueType::ms_fetch:
            case ValueType::repeat_count:
                type_name = value_type_names()[static_cast<std::size_t>(parameter.type) - 1];
                break;
            default:
                break;
            }
            report_error(location, "detectType for custom function param of type %s not implemented for identifier %s", type_name, identifier);
            return detected(ValueType::none, readable, writable);
        }
    }
    for (auto const* temporary : global_temps) {
        if (std::strcmp(temporary, identifier) == 0) {
            return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), true, true);
        }
    }
    for (auto const* address : global_address_regs) {
        if (std::strcmp(address, identifier) == 0) {
            return detected(address_or_invalid(is_scalar_swizzle(swizzle)), true, true);
        }
    }
    for (auto const& constant : global_consts) {
        if (std::strcmp(constant.name, identifier) != 0) {
            continue;
        }
        if (swizzle[0] != 0) {
            report_error(location, "swizzle not suitable: %s", identifier);
            return {};
        }
        return {.value = constant.value, .description = {.type = ValueType::constant_expression, .readable = true}};
    }
    for (auto const& constant : program->constants) {
        if (constant.name == identifier) {
            return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), true, false);
        }
    }
    for (auto& parameter : program->parameters) {
        if (parameter.name == identifier) {
            parameter.used = true;
            return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), true, false);
        }
    }
    for (auto& attribute : program->attributes) {
        if (attribute.name == identifier) {
            attribute.used = true;
            return detected(vector_or_scalar(is_scalar_swizzle(swizzle)), true, false);
        }
    }
    for (auto const& output : program->outputs) {
        if (output.name == identifier) {
            return detected(output.binding == ProgramOutputBinding::depth ? ValueType::scalar : ValueType::vector4, false, true);
        }
    }
    for (auto const& sampler : program->samplers) {
        if (sampler.name != identifier) {
            continue;
        }
        if (swizzle[0] != 0) {
            record_error(location, "Swizzle not supported for sampler");
        }
        return {.value = 0, .description = {.type = static_cast<ValueType>(sampler.type), .readable = true, .sampler_flag = sampler.level_zero}};
    }
    return {};
}

DetectedType ParserTools::detect_expression_type(parser::ParserLocation const& location, parser::SourceExpression const& expression) const {
    if (!expression.constant_expression) {
        auto const* identifier = expression.identifier;
        return detect_type(location, identifier, expression.swizzle);
    }
    if (expression.constant.scalar) {
        return detected(ValueType::scalar, true, false);
    }
    return detected(is_replicated(expression.swizzle) ? ValueType::scalar : ValueType::vector4, true, false);
}

bool ParserTools::evaluate_constant(parser::ParserLocation const& location, char const* const& identifier, double* value) const {
    parser::SourceExpression expression;
    expression.identifier = identifier;
    auto const result = detect_expression_type(location, expression);
    if (result.description.type == ValueType::constant_expression) {
        *value = result.value;
        return true;
    }
    record_error(location, "Internal error: Not a constant");
    return false;
}

void ParserTools::add_pre_flight_constant(std::vector<PreFlightSubConst>* constants, parser::ConstantVector const& constant) {
    for (auto& entry : *constants) {
        if (entry.add(constant)) {
            return;
        }
    }
    constants->push_back({});
    ASSERT(constants->back().add(constant));
}

void ParserTools::allocate_extra_consts(std::vector<PreFlightSubConst>& constants) {
    for (auto& constant : constants) {
        if (constant.count == 1) {
            auto const value = constant.values[0];
            std::size_t offset = 0;
            auto found = false;
            for (auto const& extra : extra_consts) {
                for (std::int32_t component = 0; component < 4 && !found; ++component) {
                    if (extra.used[static_cast<std::size_t>(component)] != 0 && extra.values[static_cast<std::size_t>(component)] == value) {
                        ASSERT(offset < std::size_t{INT32_MAX - 1});
                        constant.extra_consts_index = static_cast<std::int32_t>(offset);
                        constant.component = component;
                        found = true;
                    }
                }
                if (found) {
                    break;
                }
                ++offset;
            }
            if (found) {
                continue;
            }
            auto const size = extra_consts.size();
            ASSERT(size < std::size_t{INT32_MAX});
            if (static_cast<std::uint32_t>(size) != 0) {
                for (std::size_t index = 0; index != size && !found; ++index) {
                    auto& extra = extra_consts[static_cast<std::uint32_t>(index)];
                    for (std::int32_t component = 0; component < 4; ++component) {
                        if (extra.used[static_cast<std::size_t>(component)] == 0) {
                            extra.used[static_cast<std::size_t>(component)] = 1;
                            extra.values[static_cast<std::size_t>(component)] = constant.values[0];
                            constant.extra_consts_index = static_cast<std::int32_t>(index);
                            constant.component = component;
                            found = true;
                            break;
                        }
                    }
                }
                if (found) {
                    continue;
                }
            }
            ASSERT(size < std::size_t{INT32_MAX - 1});
            extra_consts.push_back({});
            auto& extra = extra_consts.back();
            extra.values[0] = constant.values[0];
            extra.used[0] = 1;
            extra.values[1] = 0;
            extra.values[2] = 0;
            extra.values[3] = 0;
            extra.used[1] = 0;
            extra.used[2] = 0;
            extra.used[3] = 0;
            constant.extra_consts_index = static_cast<std::int32_t>(size);
            constant.component = 0;
            continue;
        }
        if (constant.count < 2) {
            continue;
        }
        if (constant.count <= 3) {
            for (auto index = static_cast<std::size_t>(constant.count); index < 4; ++index) {
                constant.values[index] = 0;
            }
            constant.count = 4;
        }
        std::size_t offset = 0;
        auto found = false;
        for (auto const& extra : extra_consts) {
            if (extra.used[0] != 0 && extra.values[0] == constant.values[0] && extra.used[1] != 0 && extra.values[1] == constant.values[1] &&
                extra.used[2] != 0 && extra.values[2] == constant.values[2] && extra.used[3] != 0 && extra.values[3] == constant.values[3]) {
                ASSERT(offset < std::size_t{INT32_MAX - 1});
                found = true;
                break;
            }
            ++offset;
        }
        if (!found) {
            offset = extra_consts.size();
            ASSERT(offset < std::size_t{INT32_MAX - 1});
            extra_consts.push_back({});
            auto& extra = extra_consts.back();
            extra.values[0] = constant.values[0];
            extra.used = {1, 1, 1, 1};
            extra.values[1] = constant.values[1];
            extra.values[2] = constant.values[2];
            extra.values[3] = constant.values[3];
        }
        constant.extra_consts_index = static_cast<std::int32_t>(offset);
        constant.component = -1;
    }
}

void ParserTools::find_extra_const(std::vector<PreFlightSubConst> const& constants, parser::ConstantVector const& constant,
                                   std::array<std::uint8_t, 4> const& swizzle, char const** identifier, std::array<std::uint8_t, 4>* result) const {
    std::int32_t index = 0;
    if (constant.scalar) {
        auto const value = constant.values[0];
        auto found = false;
        for (auto const& entry : constants) {
            ASSERT(entry.extra_consts_index != -1);
            std::uint32_t component = 0;
            auto const count = entry.count;
            if (count == 1 && entry.component != -1) {
                if (!(entry.values[0] == value)) {
                    continue;
                }
                component = static_cast<std::uint32_t>(entry.component);
                found = true;
            } else if (count >= 1) {
                for (std::uint32_t candidate = 0; candidate != static_cast<std::uint32_t>(count); ++candidate) {
                    if (entry.values[candidate] == value) {
                        component = candidate;
                        found = true;
                        break;
                    }
                }
            }
            if (!found) {
                continue;
            }
            auto const replicated = static_cast<std::uint8_t>(component >= 4 ? 0 : component + 1);
            *result = {replicated, replicated, replicated, replicated};
            index = entry.extra_consts_index;
            break;
        }
        ASSERT(found);
    } else {
        auto found = false;
        for (auto const& entry : constants) {
            ASSERT(entry.extra_consts_index != -1);
            if (entry.count == 4 && entry.values[0] == constant.values[0] && entry.values[1] == constant.values[1] &&
                entry.values[2] == constant.values[2] && entry.values[3] == constant.values[3]) {
                *result = swizzle;
                index = entry.extra_consts_index;
                found = true;
                break;
            }
        }
        ASSERT(found);
    }
    char text[100];
    std::snprintf(text, sizeof(text), "$c%d", index);
    *identifier = parser->intern_identifier(text);
}

bool ParserTools::check_scalar(parser::ParserLocation const& location, std::array<std::uint8_t, 4> const& swizzle, bool scalar_required,
                               bool constant_scalar) const {
    if (swizzle[0] == 0) {
        if (!scalar_required || constant_scalar) {
            return true;
        }
    } else {
        if (constant_scalar) {
            record_error(location, "Const scalars must not have swizzle");
            return false;
        }
        if (!scalar_required || (swizzle[0] == swizzle[1] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[3])) {
            return true;
        }
    }
    record_error(location, "Scalar required");
    return false;
}

bool ParserTools::check_cross_product_mask(parser::ParserLocation const& location, parser::DestinationExpression const& destination) const {
    auto const mask = destination.mask;
    auto const valid = (mask & 8) == 0 && mask != 0;
    if (!valid) {
        record_error(location, "xpd: Invalid mask, must not have w component");
    }
    return valid;
}

bool ParserTools::check_return_state(parser::ParserLocation const& location, parser::DestinationExpression const& destination, bool void_result) const {
    if (destination.special == parser::DestinationSpecial::function_return) {
        if (void_result) {
            record_error(location, "Cannot return void");
            return false;
        }
        auto* function = cur_function.get();
        if (function->return_type == ValueType::void_value) {
            record_error(location, "Return not allowed in void function");
            return false;
        }
        if (function->has_return) {
            record_error(location, "Function already has a return");
            return false;
        }
        function->has_return = true;
        return true;
    }
    if (cur_function->has_return) {
        record_error(location, "Statements after return");
        return false;
    }
    if (destination.special == parser::DestinationSpecial::void_value || !void_result) {
        return true;
    }
    record_error(location, "Cannot assign void");
    return false;
}

bool ParserTools::check_argument(parser::ParserLocation const& location, FunctionParameter const& parameter, DetectedType detected,
                                 parser::SourceExpression const& expression, ArgumentRequirement* requirement) const {
    auto const argument_type = detected.description.type;
    if (argument_type == ValueType::none) {
        report_error(location, "Unknown argument: %s", expression.identifier);
        return false;
    }
    auto const parameter_type = parameter.type;
    if (parameter_type != argument_type) {
        auto const accepted = argument_type == ValueType::scalar && (parameter_type == ValueType::vector4 || parameter_type == ValueType::scalar);
        if (!accepted) {
            report_error(location, "Argument type %s of identifier %s not compatible with function parameter type %s", value_type_name(argument_type),
                         expression.identifier, value_type_name(parameter_type));
            return false;
        }
    }
    requirement->type = parameter_type;
    auto const qualifiers = parameter.qualifiers;
    auto const readable = has_flag(qualifiers, parser::ParameterQualifier::in);
    auto const writable = has_flag(qualifiers, parser::ParameterQualifier::out);
    requirement->readable = readable;
    requirement->writable = writable;
    if (readable && writable) {
        if (!detected.description.readable || !detected.description.writable) {
            report_error(location, "Argument for inout parameters must be read and writeable");
            return false;
        }
    } else if (writable && !detected.description.writable) {
        report_error(location, "Argument for out parameter must be writeable");
        return false;
    }
    if (expression.swizzle[0] == 0) {
        if (expression.sign != 0) {
            report_error(location, "Argument with sign not allowed as argument of a function");
            return false;
        }
        if (expression.indexed) {
            report_error(location, "Array input not allowed as argument of a function");
            return false;
        }
        return true;
    }
    if (writable) {
        report_error(location, "Argument with swizzle not allowed as argument of a function for out params");
        return false;
    }
    return true;
}

bool ParserTools::resolve_source_operand(parser::ParserLocation const& location, ArgumentRequirement const& requirement,
                                         std::vector<PreFlightSubConst> const& constants, parser::SourceExpression const& expression,
                                         Operand* operand) const {
    operand->location = location;
    DetectedType detected;
    if (!expression.constant_expression) {
        auto const* identifier = expression.identifier;
        detected = detect_type(location, identifier, expression.swizzle);
        if (detected.description.type == ValueType::none) {
            report_error(location, "Unknown identifier: %s", expression.identifier);
            return false;
        }
    } else if (!expression.constant.scalar) {
        detected = {.value = 0, .description = {.type = is_replicated(expression.swizzle) ? ValueType::scalar : ValueType::vector4, .readable = true}};
    } else {
        detected = {.value = 0, .description = {.type = ValueType::scalar, .readable = true}};
    }
    auto const found = detected.description.type;
    auto const required = requirement.type;
    auto const compatible = found == required || (found == ValueType::scalar && required == ValueType::vector4) ||
                            (found == ValueType::scalar && required == ValueType::ms_fetch) ||
                            (found == ValueType::constant_expression && required == ValueType::vector4);
    if (!compatible) {
        report_error(location, "Incompatible types. Found: %s, Required: %s. Identifier: %s", value_type_name(found), value_type_name(required),
                     expression.identifier);
        return false;
    }
    if (!detected.description.readable && requirement.readable) {
        report_error(location, "argument is write only: %s", expression.identifier);
        return false;
    }
    if (!detected.description.writable && requirement.writable) {
        report_error(location, "argument is read only: %s", expression.identifier);
        return false;
    }
    if (required == ValueType::ms_fetch) {
        if (found == ValueType::scalar && expression.sign == 0 && expression.swizzle[0] == 0 && expression.constant.scalar) {
            auto const value = expression.constant.values[0];
            std::int32_t index = -2;
            if (value == -1.0f) {
                index = -1;
            } else {
                for (std::int32_t candidate = 0; candidate <= 7; ++candidate) {
                    if (value == static_cast<float>(candidate)) {
                        index = candidate;
                        break;
                    }
                }
            }
            if (index != -2) {
                operand->indexed = false;
                operand->identifier = parser->intern_identifier("$msfetch");
                operand->array_index = index;
                operand->sign = 0;
                operand->index = parser::RegisterIndex();
                operand->swizzle = {};
                return true;
            }
        }
        record_error(location, "Invalid MS fetch index");
        return false;
    }
    if (expression.constant_expression) {
        if ((static_cast<std::uint32_t>(required) & 0xfe) != 2) {
            report_error(location, "Not implemented required type: %s", value_type_name(required));
            return false;
        }
        if (!check_scalar(location, expression.swizzle, required == ValueType::scalar, expression.constant.scalar)) {
            return false;
        }
        operand->indexed = expression.indexed;
        operand->array_index = expression.array_index;
        operand->sign = expression.sign;
        operand->index = expression.index;
        find_extra_const(constants, expression.constant, expression.swizzle, &operand->identifier, &operand->swizzle);
    } else if (found == ValueType::constant_expression) {
        if (expression.indexed) {
            record_error(location, "Must not have array index");
            return false;
        }
        if (expression.swizzle[0] != 0) {
            record_error(location, "Must not have swizzle");
            return false;
        }
        operand->swizzle = {};
        operand->indexed = false;
        operand->sign = expression.sign;
        operand->array_index = -1;
        parser::ConstantVector const constant(static_cast<float>(detected.value));
        std::array<std::uint8_t, 4> const replicated = {1, 1, 1, 1};
        find_extra_const(constants, constant, replicated, &operand->identifier, &operand->swizzle);
        auto const* resolved = operand->identifier;
        auto const* empty = empty_identifier();
        if (resolved == empty) {
            report_error(location, "Empty identifier for type: %s", value_type_name(ValueType::constant_expression));
        }
        return resolved != empty;
    } else {
        operand->indexed = expression.indexed;
        operand->array_index = expression.array_index;
        operand->sign = expression.sign;
        operand->index = expression.index;
        operand->identifier = expression.identifier;
        operand->swizzle = expression.swizzle;
    }
    if (operand->identifier != empty_identifier()) {
        return true;
    }
    report_error(location, "Empty identifier for type: %s", value_type_name(found));
    return false;
}

bool ParserTools::resolve_destination(parser::ParserLocation const& location, parser::DestinationExpression const& destination, ValueType return_type,
                                      Destination* result) const {
    result->location = location;
    if (destination.special == parser::DestinationSpecial::function_return) {
        result->mask = 0;
        result->identifier = parser->intern_identifier("$return");
        if (return_type == ValueType::vector4) {
            return true;
        }
        report_error(location, "Internal error: return type other than vec4 not supported right now: %s", value_type_name(return_type));
        return false;
    }
    if (destination.special == parser::DestinationSpecial::void_value) {
        result->mask = 0;
        result->identifier = parser->intern_identifier("$void");
        return true;
    }
    std::array<std::uint8_t, 4> const no_swizzle = {};
    auto const* identifier = destination.identifier;
    auto const detected = detect_type(location, identifier, no_swizzle);
    auto const type = detected.description.type;
    if (type == ValueType::none) {
        report_error(location, "Unknown identifier: %s", destination.identifier);
        return false;
    }
    if (!detected.description.writable) {
        report_error(location, "Identifier is read only: %s", destination.identifier);
        return false;
    }
    result->identifier = destination.identifier;
    result->mask = destination.mask;
    if (type < ValueType::vector4 || type > ValueType::invalid) {
        report_error(location, "Unsupported type %d for output: %s", static_cast<std::int32_t>(type), destination.identifier);
        return false;
    }
    auto const* name = destination.identifier;
    for (auto const& output : program->outputs) {
        if (output.name != name) {
            continue;
        }
        if (output.binding == ProgramOutputBinding::depth && destination.mask != 0) {
            report_error(location, "depth output must not have mask: %s", name);
            return false;
        }
        return true;
    }
    return true;
}

namespace {
using BindingNames = std::array<char const*, 5>;

struct NamedBinding {
    BindingNames names;
    ProgramParameterBinding type;
};
}

void ParserTools::resolve_parameter_binding(parser::ParserLocation const& location, parser::ParameterBinding const& binding,
                                            parser::ParameterDeclaration const& declaration) {
    auto const& parts = binding.parts;
    auto const& ranges = binding.ranges;
    auto const empty = empty_identifier();
    auto const populated = parts[0] != empty && parts[1] != empty;
    auto const depth2 = populated && parts[2] == empty;
    auto const depth3 = populated && parts[2] != empty && parts[3] == empty;
    auto const depth4 = populated && parts[2] != empty && parts[3] != empty && parts[4] == empty;
    auto const depth5 = populated && parts[2] != empty && parts[3] != empty && parts[4] != empty;
    auto const mask = binding.range_mask();
    auto const array = declaration.array;
    auto const count = declaration.count;
    auto const matches = [&](BindingNames const& names) {
        for (std::size_t index = 0; index < names.size() && names[index] != nullptr; ++index) {
            if (std::strcmp(parts[index], names[index]) != 0) {
                return false;
            }
        }
        return true;
    };
    auto const add = [&](ProgramParameterBinding type, std::int32_t parameter_count, std::uint8_t array_parameter) -> ProgramParameter& {
        program->parameters.emplace_back();
        auto& parameter = program->parameters.back();
        parameter.name = declaration.name;
        parameter.binding = type;
        parameter.count = parameter_count;
        parameter.array_parameter = array_parameter;
        return parameter;
    };
    auto const matches_any = [&](std::initializer_list<NamedBinding> const& bindings, std::int32_t parameter_count, std::uint8_t array_parameter) {
        for (auto const& named : bindings) {
            if (matches(named.names)) {
                add(named.type, parameter_count, array_parameter);
                return true;
            }
        }
        return false;
    };
    if (!array) {
        if (mask == parser::BindingIndexShape::first_single && depth2 && matches({"program", "env"})) {
            add(ProgramParameterBinding::program_env, 1, 0).index = ranges[0].first;
            return;
        }
    } else if (mask == parser::BindingIndexShape::first_range && depth2 && matches({"program", "env"})) {
        if (count != ranges[0].last - ranges[0].first + 1) {
            report_error(location, "Invalid ranges or sizes");
            return;
        }
        add(ProgramParameterBinding::program_env, count, 1).index = ranges[0].first;
        return;
    }
    if (array && count == 4 && mask == parser::BindingIndexShape::none) {
        if (depth3 && matches_any({{{"state", "matrix", "projection"}, ProgramParameterBinding::matrix_projection},
                                   {{"state", "matrix", "mvp"}, ProgramParameterBinding::matrix_model_view_projection},
                                   {{"state", "matrix", "vp"}, ProgramParameterBinding::matrix_view_projection},
                                   {{"state", "matrix", "prevframe_vp"}, ProgramParameterBinding::matrix_previous_frame_view_projection},
                                   {{"state", "matrix", "modelview"}, ProgramParameterBinding::matrix_model_view},
                                   {{"state", "matrix", "view"}, ProgramParameterBinding::matrix_view}},
                                  4, 1)) {
            return;
        }
        if (depth4 && matches_any({{{"state", "matrix", "modelview", "inverse"}, ProgramParameterBinding::matrix_model_view_inverse},
                                   {{"state", "matrix", "modelview", "invtrans"}, ProgramParameterBinding::matrix_inverse_transpose},
                                   {{"state", "matrix", "view", "invtrans"}, ProgramParameterBinding::matrix_inverse_transpose}},
                                  4, 1)) {
            return;
        }
        if (depth3 && matches_any({{{"state", "shadow", "curlightmatrix"}, ProgramParameterBinding::shadow_current_light_matrix},
                                   {{"state", "shadow", "hqoffsets"}, ProgramParameterBinding::shadow_hq_offsets},
                                   {{"state", "shadow", "curlighthqoffsets"}, ProgramParameterBinding::shadow_current_light_hq_offsets}},
                                  4, 1)) {
            return;
        }
    }
    if (!array) {
        if (mask == parser::BindingIndexShape::third_single && depth4 && matches({"state", "matrix", "modelview", "row"})) {
            if (ranges[2].first == 2) {
                add(ProgramParameterBinding::matrix_model_view_row, 1, 0);
                return;
            }
            report_error(location, "Only index = 2 is supported");
        }
        if (mask == parser::BindingIndexShape::third_single && depth4 && matches({"state", "matrix", "view", "row"})) {
            if (ranges[2].first == 2) {
                add(ProgramParameterBinding::matrix_model_view_row, 1, 0);
                return;
            }
            report_error(location, "Only index = 2 is supported");
        }
        if (mask == parser::BindingIndexShape::fourth_single && depth5 && matches({"state", "matrix", "modelview", "invtrans", "row"})) {
            if (ranges[3].first == 3) {
                add(ProgramParameterBinding::matrix_model_view_inverse_transpose_row, 1, 0);
                return;
            }
            report_error(location, "Only index = 3 is supported");
        }
        if (mask == parser::BindingIndexShape::fourth_single && depth5 && matches({"state", "matrix", "view", "invtrans", "row"})) {
            if (ranges[3].first == 3) {
                add(ProgramParameterBinding::matrix_model_view_inverse_transpose_row, 1, 0);
                return;
            }
            report_error(location, "Only index = 3 is supported");
        }
    }
    if (array && count == 3 && mask == parser::BindingIndexShape::none && depth3 && matches({"state", "matrix", "eyetoworld3"})) {
        add(ProgramParameterBinding::eye_to_world3, 3, 1);
        return;
    }
    if (!array) {
        if (mask == parser::BindingIndexShape::second_single && depth3 && matches({"state", "user", "global"})) {
            auto const first = ranges[1].first;
            if (static_cast<std::uint32_t>(first) >= 0x20) {
                report_error(location, "Invalid user vector index");
                return;
            }
            add(ProgramParameterBinding::user_vector, 1, 0).index = first;
            return;
        }
    } else if (count >= 1 && mask == parser::BindingIndexShape::second_range && depth3 && matches({"state", "user", "global"})) {
        auto const first = ranges[1].first;
        auto const last = ranges[1].last;
        if (static_cast<std::uint32_t>(first) > 0x1f || last < first || last >= 0x20) {
            report_error(location, "Invalid user vector range");
            return;
        }
        auto const size = last - first + 1;
        if (count != size) {
            report_error(location, "Invalid ranges or sizes");
            return;
        }
        add(ProgramParameterBinding::user_vector, size, 1).index = first;
        return;
    }
    if (!array) {
        if (mask == parser::BindingIndexShape::first_single && depth3) {
            static constexpr std::array LIGHTS = {NamedBinding{{"state", "light", "position"}, ProgramParameterBinding::light_position},
                                                  NamedBinding{{"state", "light", "diffuse"}, ProgramParameterBinding::light_diffuse},
                                                  NamedBinding{{"state", "light", "ambient"}, ProgramParameterBinding::light_ambient}};
            for (auto const& named : LIGHTS) {
                if (matches(named.names)) {
                    add(named.type, 1, 0).index = ranges[0].first;
                    return;
                }
            }
        }
        if (mask == parser::BindingIndexShape::none && depth3 &&
            matches_any({{{"state", "material", "workflow"}, ProgramParameterBinding::material_workflow},
                         {{"state", "material", "color"}, ProgramParameterBinding::material_color},
                         {{"state", "clip", "plane"}, ProgramParameterBinding::clip_plane},
                         {{"state", "viewport", "ndc_to_wincoord_conversion"}, ProgramParameterBinding::ndc_to_window_coordinate_conversion},
                         {{"state", "ambient", "mask"}, ProgramParameterBinding::ambient_mask},
                         {{"state", "queue", "lodfade"}, ProgramParameterBinding::queue_lod_fade},
                         {{"state", "view", "worldpos"}, ProgramParameterBinding::view_world_position}},
                        1, 0)) {
            return;
        }
    }
    if (array && count == 12 && mask == parser::BindingIndexShape::none && depth3 && matches({"state", "shadow", "matrices"})) {
        add(ProgramParameterBinding::shadow_matrices, 12, 1);
        return;
    }
    if (array && count == 3 && mask == parser::BindingIndexShape::none && depth3 && matches({"state", "shadow", "consts"})) {
        add(ProgramParameterBinding::shadow_consts, 3, 1);
        return;
    }
    std::string text;
    describe_binding(declaration.array, binding, text);
    report_error(location, "Unknown param binding: %s", text.c_str());
}

void ParserTools::declare_parameter(parser::ParserLocation const& location, char const* const& name, parser::ParameterBinding const& binding) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    if (binding.binds_constant) {
        program->constants.emplace_back();
        auto& constant = program->constants.back();
        constant.name = name;
        auto const& source = binding.constant;
        constant.values = source.scalar ? std::array<float, 4>{source.values[0], source.values[0], source.values[0], source.values[0]} : source.values;
        return;
    }
    resolve_parameter_binding(location, binding, {.name = name});
}

void ParserTools::declare_array_parameter(parser::ParserLocation const& location, char const* const& name, bool array, std::int32_t count,
                                          parser::ParameterBinding const& binding) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    if (binding.binds_constant) {
        report_error(location, "Arrays of consts not supported: %s", name);
        return;
    }
    resolve_parameter_binding(location, binding, {.name = name, .array = array, .count = count});
}

void ParserTools::declare_loop_parameter(parser::ParserLocation const& location, char const* const& name, parser::ParameterBinding const& binding) {
    if (cur_function != nullptr) {
        record_error(location, "Internal error");
        return;
    }
    if (is_identifier_declared(location, name)) {
        return;
    }
    std::string text;
    describe_binding(0, binding, text);
    report_error(location, "Unknown param binding: %s", text.c_str());
}

void ParserTools::report_error(parser::ParserLocation const& location, char const* format, ...) const {
    auto copied_location = location;
    va_list arguments;
    va_start(arguments, format);
    parser->report_error_arguments(&copied_location, format, arguments);
    va_end(arguments);
}

void ParserTools::declare_option(parser::ParserLocation const& location, char const* const& name) const {
    struct NamedOption {
        char const* name;
        std::uint16_t option_bit;
    };
    static constexpr std::array NAMED_OPTIONS = {
        NamedOption{.name = "printRendererCode", .option_bit = 0x4},   NamedOption{.name = "noOptimizationNVIDIA", .option_bit = 0x10},
        NamedOption{.name = "noOptimizationAMD", .option_bit = 0x20},  NamedOption{.name = "noOptimizationINTEL", .option_bit = 0x40},
        NamedOption{.name = "simpleOptimization", .option_bit = 0x80}, NamedOption{.name = "noOptimization", .option_bit = 0x8},
        NamedOption{.name = "enableStrictness", .option_bit = 0x1},    NamedOption{.name = "IEEE_Strictness", .option_bit = 0x2},
    };
    for (auto const& option : NAMED_OPTIONS) {
        if (std::strcmp(name, option.name) == 0) {
            program->options = static_cast<std::uint16_t>(program->options | option.option_bit);
            return;
        }
    }
    if (is_vertex_program) {
        if (std::strcmp(name, "ARB_position_invariant") != 0) {
            report_error(location, "unsupported option: %s", name);
        }
        return;
    }
    if (std::strcmp(name, "ARB_precision_hint_fastest") != 0) {
        report_error(location, "unsupported option: %s", name);
        return;
    }
    program->options = static_cast<std::uint16_t>(program->options | 0x100);
}

ParserTools::~ParserTools() = default;

ParserTools::ParserTools(LowLevelShaderProgram* program, LowLevelShaderParser* parser)
    : ConstantEvaluationContext{.parser = parser}, program(program), is_fragment_program(program->type == ProgramType::fragment),
      is_vertex_program(program->type == ProgramType::vertex) {}

namespace {
ArgumentRequirement readable_requirement(bool scalar) {
    return {.name = nullptr, .type = scalar ? ValueType::scalar : ValueType::vector4, .readable = true, .writable = false, .sampler_flag = false};
}

Statement instruction_statement(parser::ParserLocation const& location, Opcode opcode, bool saturate, std::int32_t operand_count) {
    Statement statement(location, StatementKind::instruction, operand_count);
    statement.opcode = opcode;
    statement.saturate = saturate;
    statement.name = empty_identifier();
    return statement;
}
}

void ParserTools::collect_expression_constant(parser::ParserLocation const& location, std::vector<PreFlightSubConst>& constants,
                                              parser::SourceExpression const& expression) const {
    if (expression.constant_expression) {
        add_pre_flight_constant(&constants, expression.constant);
        return;
    }
    auto const* identifier = expression.identifier;
    auto const detected = detect_type(location, identifier, expression.swizzle);
    if (detected.description.type != ValueType::constant_expression) {
        return;
    }
    parser::ConstantVector const constant(static_cast<float>(detected.value));
    add_pre_flight_constant(&constants, constant);
}

void ParserTools::compile_return(parser::ParserLocation const& location, parser::SourceExpression const& expression) {
    if (cur_function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (cur_function->return_type == ValueType::void_value) {
        record_error(location, "Function does not have a return type");
        return;
    }
    if (cur_function->has_return) {
        record_error(location, "Function already has a return");
        return;
    }
    std::vector<PreFlightSubConst> constants;
    collect_expression_constant(location, constants, expression);
    allocate_extra_consts(constants);
    cur_function->has_return = true;
    Statement statement(location, StatementKind::function_return, 1);
    statement.opcode = Opcode::none;
    statement.saturate = false;
    auto const requirement = readable_requirement(false);
    resolve_source_operand(location, requirement, constants, expression, &statement.operands[0]);
    cur_function->statements.push_back(statement);
}

void ParserTools::compile_move(parser::ParserLocation const& location, parser::DestinationExpression const& destination,
                               parser::SourceExpression const& source) {
    if (cur_function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (cur_function->has_return) {
        record_error(location, "Statements after return");
        return;
    }
    std::vector<PreFlightSubConst> constants;
    collect_expression_constant(location, constants, source);
    allocate_extra_consts(constants);
    auto statement = instruction_statement(location, Opcode::move, 0, 1);
    resolve_destination(location, destination, cur_function->return_type, &statement.destination);
    auto const requirement = readable_requirement(false);
    resolve_source_operand(location, requirement, constants, source, &statement.operands[0]);
    cur_function->statements.push_back(statement);
}

void ParserTools::compile_instruction(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                                      std::array<parser::SourceExpression const*, 3> const& sources, std::array<bool, 3> const& scalars,
                                      std::int32_t count, bool saturate) {
    if (cur_function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (!check_return_state(location, destination, false)) {
        return;
    }
    std::vector<PreFlightSubConst> constants;
    for (std::int32_t index = 0; index < count; ++index) {
        collect_expression_constant(location, constants, *sources[static_cast<std::size_t>(index)]);
    }
    allocate_extra_consts(constants);
    auto statement = instruction_statement(location, opcode, saturate, count);
    resolve_destination(location, destination, cur_function->return_type, &statement.destination);
    for (std::int32_t index = 0; index < count; ++index) {
        auto const position = static_cast<std::size_t>(index);
        auto const requirement = readable_requirement(scalars[position]);
        resolve_source_operand(location, requirement, constants, *sources[position], &statement.operands[position]);
    }
    cur_function->statements.push_back(statement);
}

void ParserTools::compile_one_operand(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                                      parser::SourceExpression const& source, bool saturate, bool scalar) {
    compile_instruction(location, opcode, destination, {&source, nullptr, nullptr}, {scalar, false, false}, 1, saturate);
}

void ParserTools::compile_two_operands(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                                       parser::SourceExpression const& first, parser::SourceExpression const& second, bool saturate,
                                       bool first_scalar, bool second_scalar) {
    compile_instruction(location, opcode, destination, {&first, &second, nullptr}, {first_scalar, second_scalar, false}, 2, saturate);
}

void ParserTools::compile_three_operands(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                                         parser::SourceExpression const& first, parser::SourceExpression const& second,
                                         parser::SourceExpression const& third, bool saturate, bool first_scalar,
                                         bool second_scalar, bool third_scalar) {
    compile_instruction(location, opcode, destination, {&first, &second, &third}, {first_scalar, second_scalar, third_scalar}, 3, saturate);
}

void ParserTools::compile_multiply_add(parser::ParserLocation const& location, bool subtract, parser::DestinationExpression const& destination,
                                       parser::SourceExpression const& first, parser::SourceExpression const& second,
                                       parser::SourceExpression const& third) {
    if (cur_function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (!check_return_state(location, destination, false)) {
        return;
    }
    auto addend = third;
    if (subtract) {
        addend.sign = addend.sign == -1 ? 1 : -1;
    }
    std::vector<PreFlightSubConst> constants;
    collect_expression_constant(location, constants, first);
    collect_expression_constant(location, constants, second);
    collect_expression_constant(location, constants, addend);
    allocate_extra_consts(constants);
    auto statement = instruction_statement(location, Opcode::multiply_add, 0, 3);
    resolve_destination(location, destination, cur_function->return_type, &statement.destination);
    auto const requirement = readable_requirement(false);
    resolve_source_operand(location, requirement, constants, first, &statement.operands[0]);
    resolve_source_operand(location, requirement, constants, second, &statement.operands[1]);
    resolve_source_operand(location, requirement, constants, addend, &statement.operands[2]);
    cur_function->statements.push_back(statement);
}

bool ParserTools::collect_extra_consts(parser::ParserLocation const& location, std::vector<PreFlightSubConst>* constants,
                                       parser::SourceExpression const* first, parser::SourceExpression const* second,
                                       parser::SourceExpression const* third) {
    std::array<parser::SourceExpression const*, 3> const expressions = {first, second, third};
    for (auto const* expression : expressions) {
        if (expression == nullptr) {
            break;
        }
        collect_expression_constant(location, *constants, *expression);
    }
    allocate_extra_consts(*constants);
    return true;
}

void ParserTools::compile_break(parser::ParserLocation const& location) {
    auto* function = cur_function.get();
    if (function == nullptr) {
        record_error(location, "Internal error: stmt out of function");
        return;
    }
    if (function->has_return) {
        return;
    }
    function->statements.push_back(instruction_statement(location, Opcode::break_loop, 0, 0));
}

void ParserTools::begin_repeat(parser::ParserLocation const& location, std::uint32_t count, char const* const* register_name) {
    auto repeat_count = count;
    auto valid = true;
    if (register_name != nullptr) {
        parser::SourceExpression expression;
        expression.identifier = *register_name;
        auto const detected = detect_expression_type(location, expression);
        repeat_count = static_cast<std::uint32_t>(static_cast<std::int32_t>(detected.value));
        if (detected.description.type != ValueType::constant_expression) {
            report_error(location, "Unknown loop register %s", *register_name);
            repeat_count = count;
            valid = false;
        }
    }
    if (valid && repeat_count > 0xff) {
        report_error(location, "Illegal repeat value %d. Allowed is 0..255", repeat_count);
        valid = false;
    }
    if (valid) {
        auto const& counts = repeat_counts;
        auto const known = counts[0] == static_cast<std::int32_t>(repeat_count) || counts[1] == static_cast<std::int32_t>(repeat_count) ||
                           counts[2] == static_cast<std::int32_t>(repeat_count) || counts[3] == static_cast<std::int32_t>(repeat_count);
        if (!known) {
            auto stored = false;
            for (auto& slot : repeat_counts) {
                if (slot == -1) {
                    slot = static_cast<std::int32_t>(repeat_count);
                    stored = true;
                    break;
                }
            }
            if (!stored) {
                report_error(location, "Too many repeats with different counts or loop registers used. Up to %d unique loop counts or registers alowed", 4);
            }
        }
    }
    if (in_repeat) {
        report_error(location, "Nested repeat blocks not allowed");
    } else {
        in_repeat = true;
    }
    auto statement = instruction_statement(location, Opcode::repeat, 0, 1);
    statement.operands[0].identifier = parser->intern_identifier("$repeatcount");
    statement.operands[0].array_index = static_cast<std::int32_t>(repeat_count);
    cur_function->statements.push_back(statement);
}

void ParserTools::end_repeat(parser::ParserLocation const& location) {
    if (in_repeat) {
        in_repeat = false;
    } else {
        report_error(location, "Not in repeat block");
    }
    cur_function->statements.push_back(instruction_statement(location, Opcode::end_repeat, 0, 0));
}

void ParserTools::begin_if(parser::ParserLocation const& location, parser::SourceExpression const& left, std::uint8_t comparison,
                           parser::SourceExpression const& right) {
    auto const depth = if_depth;
    if_depth = depth + 1;
    if (depth >= 20) {
        report_error(location, "Too highly nested if block");
        return;
    }
    auto const index = static_cast<std::uint32_t>(comparison) - 1;
    if (index >= 6) {
        report_error(location, "if: Unsupported operator %d", static_cast<std::uint32_t>(comparison));
        return;
    }
    auto const scalar = [](std::array<std::uint8_t, 4> const& swizzle) {
        return swizzle[0] == swizzle[1] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[3];
    };
    if (!scalar(left.swizzle) || !scalar(right.swizzle)) {
        report_error(location, "Swizzle needs to be scalar");
        return;
    }
    std::vector<PreFlightSubConst> constants;
    collect_expression_constant(location, constants, left);
    collect_expression_constant(location, constants, right);
    allocate_extra_consts(constants);
    std::array<Opcode, 6> const opcodes = {Opcode::if_equal, Opcode::if_less_equal, Opcode::if_less, Opcode::if_not_equal, Opcode::if_greater, Opcode::if_greater_equal};
    auto statement = instruction_statement(location, opcodes[index], 0, 2);
    auto const requirement = readable_requirement(true);
    resolve_source_operand(location, requirement, constants, left, &statement.operands[0]);
    resolve_source_operand(location, requirement, constants, right, &statement.operands[1]);
    cur_function->statements.push_back(statement);
}

void ParserTools::begin_else(parser::ParserLocation const& location) {
    if (if_depth < 0) {
        report_error(location, "Not in if block");
        return;
    }
    cur_function->statements.push_back(instruction_statement(location, Opcode::else_branch, 0, 0));
}

void ParserTools::end_if(parser::ParserLocation const& location) {
    auto const depth = if_depth;
    if_depth = depth - 1;
    if (depth <= 0) {
        report_error(location, "Not in if block");
        return;
    }
    cur_function->statements.push_back(instruction_statement(location, Opcode::end_if, 0, 0));
}
}
