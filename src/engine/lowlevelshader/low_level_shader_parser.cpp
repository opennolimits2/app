#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/ast_function_parameter_list.hpp"
#include "engine/lowlevelshader/ast_if_statement.hpp"
#include "engine/lowlevelshader/ast_program.hpp"
#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/ast_statement_list.hpp"
#include "engine/lowlevelshader/low_level_shader_grammar.hpp"
#include "engine/lowlevelshader/low_level_shader_nodes.hpp"
#include "engine/lowlevelshader/low_level_shader_scanner.hpp"
#include "engine/lowlevelshader/low_level_shader_value.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/material_shader.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/numbered_source.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_preprocessor.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {
char const* empty_interned_text() {
    static constexpr char EMPTY_TEXT = 0;
    return &EMPTY_TEXT;
}

}

namespace engine::lowlevelshader {
std::optional<LowLevelShaderParser::Component> LowLevelShaderParser::component_from_letter(char letter) {
    switch (letter) {
    case 'x':
        return Component{.index = 1, .color = false};
    case 'y':
        return Component{.index = 2, .color = false};
    case 'z':
        return Component{.index = 3, .color = false};
    case 'w':
        return Component{.index = 4, .color = false};
    case 'r':
        return Component{.index = 1, .color = true};
    case 'g':
        return Component{.index = 2, .color = true};
    case 'b':
        return Component{.index = 3, .color = true};
    case 'a':
        return Component{.index = 4, .color = true};
    default:
        return std::nullopt;
    }
}

std::array<std::uint8_t, 4> LowLevelShaderParser::parse_swizzle(std::int32_t line, char const* const& text) {
    std::array<std::uint8_t, 4> swizzle{};
    auto length = std::strlen(text);
    auto invalid = length != 1 && length != 4;
    if (!invalid) {
        auto uses_color = false;
        auto uses_position = false;
        for (std::size_t index = 0; index < length; ++index) {
            auto component = component_from_letter(text[index]);
            if (!component) {
                invalid = true;
                continue;
            }
            swizzle[index] = component->index;
            uses_color = uses_color || component->color;
            uses_position = uses_position || !component->color;
        }
        if (length == 1) {
            swizzle[3] = swizzle[0];
            swizzle[1] = swizzle[0];
            swizzle[2] = swizzle[0];
        }
        invalid = invalid || (uses_color && uses_position) || (uses_color && program_type != ProgramType::fragment);
    }
    if (invalid) {
        parser::ParserLocation location = {.line = line, .source_index = source_index};
        report_error(&location, "Invalid swizzle '%s'", text);
    }
    return swizzle;
}

std::uint32_t LowLevelShaderParser::parse_mask(std::int32_t line, char const* const& text) {
    std::uint32_t mask = 0;
    auto length = std::strlen(text);
    auto invalid = length - 1 > 3;
    if (!invalid) {
        auto uses_color = false;
        for (std::size_t index = 0; index < length; ++index) {
            auto component = component_from_letter(text[index]);
            if (!component) {
                invalid = true;
                continue;
            }
            auto bit = 1u << (component->index - 1);
            if ((mask & ~(bit - 1)) != 0) {
                invalid = true;
            }
            mask |= bit;
            uses_color = uses_color || component->color;
        }
        invalid = invalid || (uses_color && program_type != ProgramType::fragment);
    }
    if (invalid) {
        parser::ParserLocation location = {.line = line, .source_index = source_index};
        report_error(&location, "Invalid mask '%s'", text);
    }
    return mask;
}
}

namespace engine::lowlevelshader {

char const* LowLevelShaderParser::intern_identifier(char const* text) {
    if (text[0] == 0) {
        return empty_identifier();
    }
    return identifier_pool.intern(text);
}

char const* LowLevelShaderParser::intern_identifier(char const* text, std::size_t length) {
    if (length == 0) {
        return empty_identifier();
    }
    return identifier_pool.intern(text);
}

char const* LowLevelShaderParser::intern_identifier(std::string const& text) {
    if (text.empty()) {
        return empty_identifier();
    }
    return identifier_pool.intern(text.c_str());
}

LowLevelShaderParser::LowLevelShaderParser()
    : scanner(std::make_unique<LowLevelShaderScanner>(this)), preprocessor(std::make_unique<ShaderPreprocessor>()),
      return_destination(parser::DestinationSpecial::function_return), void_destination(parser::DestinationSpecial::void_value) {
    preprocessor->set_base_path(FilePath("base:data/shaders"));
}

LowLevelShaderParser::~LowLevelShaderParser() = default;

void LowLevelShaderParser::add_defines(ShaderDefines const& defines) {
    preprocessor->add_defines(defines);
}

bool LowLevelShaderParser::parse(ProgramType shader_type, FilePath const& path, bool dumps_program, char const* text,
                                 LowLevelShaderProgram& program) {
    std::string preprocessed;
    if (parsed) {
        parser::ParserLocation const location = {.line = 0, .source_index = source_index};
        record_error(&location, "parse must only be called once");
        return false;
    }
    parsed = true;
    program_type = shader_type;
    program.clear();
    program.type = shader_type;
    program.source_path = path.text;
    auto result = false;
    if (!preprocessor->process(path, preprocessed)) {
        if (preprocessor->has_error()) {
            parser::ParserLocation const location = {.line = 0, .source_index = source_index};
            record_error(&location, preprocessor->error_text().c_str());
        }
        result = !has_error;
    } else {
        begin_input(preprocessed.c_str(), path);
        auto const grammar_result = parse_low_level_grammar();
        end_input();
        if (grammar_result == BisonResult::accepted && !has_error) {
            ParserTools tools(&program, this);
            if (program_root != nullptr) {
                for (auto* declaration : program_root->declarations) {
                    declaration->execute(&tools);
                }
            }
            tools.compile_program();
            result = !has_error;
        }
    }
    if (preprocessed.empty() || (!has_error && !dumps_program)) {
        return result;
    }
    if (has_error) {
        log_at_level(LogLevel::detail)("Error in lowlevelshader: %s\n", error_message.c_str());
    }
    auto const listing_options = ListingOption::skip_blank;
    auto const dump = numbered_source(preprocessed.c_str(), &listing_options);
    log_at_level(LogLevel::detail)("%s\n%s\n..Dump\n", text != nullptr ? text : "Dump...", dump.c_str());
    return result;
}

using parser::ParserValue;

namespace {
constexpr std::int32_t final_state = 3;

constexpr std::int32_t LAST_TABLE_INDEX = 0x159;

constexpr std::int32_t TOKEN_SYMBOL_COUNT = 53;

constexpr std::int32_t default_action = -229;

constexpr std::int32_t MAXIMUM_TOKEN = 0x123;

constexpr std::int32_t EMPTY_TOKEN = -2;

constexpr std::int32_t END_OF_INPUT = 0;

constexpr std::size_t MAXIMUM_STACK_DEPTH = 10000;
}

void LowLevelShaderParser::reduce_rule(std::int32_t rule, ParserValue& result, nlvm::ParserLocation& result_location, ParserValue const* top,
                                       nlvm::ParserLocation const* locations) {
    auto const line = [&](std::int32_t offset) { return locations[offset].first_line; };
    auto const value = [&](std::int32_t offset) -> ParserValue const& { return top[offset]; };
    switch (rule) {
    case 2:
        create_program();
        break;
    case 4:
        add_declaration(line(0), value(0).node_as<parser::ASTDeclaration>());
        break;
    case 13:
        result.node = create_attribute(line(-5), value(-3).identifier, value(-1).attribute_binding);
        break;
    case 17:
        result.node = create_output(line(-5), value(-3).identifier, value(-1).output_binding);
        break;
    case 18:
        result.node = create_sampler(line(-6), value(-6).declaration, value(-4).identifier, value(-2).integer);
        break;
    case 19:
        result.node = create_function(line(-4), value(-4).declaration, value(-2).node_as<parser::ASTFunctionParameterList>(),
                                                         value(0).node_as<parser::ASTStatement>());
        break;
    case 20:
        result.node = create_global_variable(line(-1), value(-1).declaration);
        break;
    case 21:
        result.node = create_global_constant_vector(line(-3), value(-3).declaration, value(-1).constant);
        break;
    case 22:
        result.node = create_global_constant(line(-5), value(-3).identifier, value(-1).node_as<parser::ASTExpr>());
        break;
    case 23:
        result.node = create_option(line(-2), value(-1).identifier);
        break;
    case 24:
        result.declaration = parser::VariableDeclaration();
        result.declaration.type = value(-2).value_type;
        result.declaration.name = value(0).identifier;
        result.declaration.leading_qualifiers = static_cast<parser::ParameterQualifier>(value(-3).integer);
        result.declaration.trailing_qualifiers = static_cast<parser::ParameterQualifier>(value(-1).integer);
        result_location = locations[0];
        break;
    case 25:
        result.value_type = ValueType::void_value;
        break;
    case 26:
        result.value_type = ValueType::vector4;
        break;
    case 27:
        result.value_type = ValueType::address;
        break;
    case 28:
        result.value_type = ValueType::scalar;
        break;
    case 29:
        result.value_type = ValueType::sampler_2d;
        break;
    case 30:
        result.value_type = ValueType::sampler_2d_ms;
        break;
    case 31:
        result.value_type = ValueType::sampler_cube;
        break;
    case 32:
        result.value_type = ValueType::sampler_shadow;
        break;
    case 94:
        result.integer = 5;
        break;
    case 95:
        result.integer = 3;
        break;
    case 96:
        result.integer = 6;
        break;
    case 97:
        result.integer = 2;
        break;
    case 98:
        result.integer = 1;
        break;
    case 99:
        result.integer = 4;
        break;
    case 33:
    case 48:
        result.node = nullptr;
        break;
    case 34:
    case 177:
        result.node = value(0).node;
        break;
    case 117:
        result.identifier = value(0).identifier;
        break;
    case 35:
        result.node = add_parameter(create_parameter_list(), value(0).node_as<parser::ASTFunctionParameter>());
        break;
    case 36:
        result.node = add_parameter(value(-2).node_as<parser::ASTFunctionParameterList>(), value(0).node_as<parser::ASTFunctionParameter>());
        break;
    case 37:
        result.node = create_parameter(line(0), value(0).declaration);
        break;
    case 38:
    case 116:
    case 161:
        result.integer = 0;
        break;
    case 105:
        result.swizzle = {};
        break;
    case 39:
    case 40:
    case 114:
        result.integer = value(0).integer;
        break;
    case 106:
        result.swizzle = value(0).swizzle;
        break;
    case 41:
        result.integer = combine_parameter_directions(line(0), value(-1).integer, value(0).integer);
        break;
    case 42:
    case 163:
        result.integer = 1;
        break;
    case 43:
        result.integer = 2;
        break;
    case 44:
        result.integer = 4;
        break;
    case 45:
        result.integer = 6;
        break;
    case 46:
        result.integer = 8;
        break;
    case 47:
        result.node = add_statement(value(-1).node_as<parser::ASTStatementList>(), value(0).node_as<parser::ASTStatement>());
        break;
    case 58:
        result.node = create_empty(line(0));
        break;
    case 59:
        result.node = create_block(line(-2), value(-1).node_as<parser::ASTStatement>());
        break;
    case 60:
        result.node = create_move(line(-3), value(-3).destination, value(-1).source);
        break;
    case 61:
        result.node = create_add_statement(line(-5), value(-5).destination, value(-3).source, value(-1).source);
        break;
    case 62:
        result.node = create_subtract_statement(line(-5), value(-5).destination, value(-3).source, value(-1).source);
        break;
    case 63:
        result.node = create_multiply_statement(line(-5), value(-5).destination, value(-3).source, value(-1).source);
        break;
    case 64:
        result.node = create_set_less_than_statement(line(-5), value(-5).destination, value(-3).source, value(-1).source);
        break;
    case 65:
        result.node = create_set_less_than_statement(line(-5), value(-5).destination, value(-1).source, value(-3).source);
        break;
    case 66:
        result.node = create_set_greater_equal_statement(line(-5), value(-5).destination, value(-3).source, value(-1).source);
        break;
    case 67:
        result.node = create_set_greater_equal_statement(line(-5), value(-5).destination, value(-1).source, value(-3).source);
        break;
    case 68:
        result.node = create_multiply_add(line(-7), false, value(-7).destination, value(-5).source, value(-3).source, value(-1).source);
        break;
    case 69:
        result.node = create_multiply_add(line(-7), true, value(-7).destination, value(-5).source, value(-3).source, value(-1).source);
        break;
    case 70:
        result.node = create_return(line(-2), value(-1).source);
        break;
    case 71:
        result.node = create_add_statement(line(-4), return_destination, value(-3).source, value(-1).source);
        break;
    case 72:
        result.node = create_subtract_statement(line(-4), return_destination, value(-3).source, value(-1).source);
        break;
    case 73:
        result.node = create_multiply_statement(line(-4), return_destination, value(-3).source, value(-1).source);
        break;
    case 74:
        result.node = create_set_less_than_statement(line(-4), return_destination, value(-3).source, value(-1).source);
        break;
    case 75:
        result.node = create_set_less_than_statement(line(-4), return_destination, value(-1).source, value(-3).source);
        break;
    case 76:
        result.node = create_set_greater_equal_statement(line(-4), return_destination, value(-3).source,
                                                                           value(-1).source);
        break;
    case 77:
        result.node = create_set_greater_equal_statement(line(-4), return_destination, value(-1).source,
                                                                           value(-3).source);
        break;
    case 78:
        result.node = create_multiply_add(line(-6), false, return_destination, value(-5).source, value(-3).source,
                                                             value(-1).source);
        break;
    case 79:
        result.node = create_multiply_add(line(-6), true, return_destination, value(-5).source, value(-3).source,
                                                             value(-1).source);
        break;
    case 80:
        result.node = create_function_call_without_result(line(-2), void_destination, value(-2).identifier,
                                                                             value(-1).arguments);
        break;
    case 81:
        result.node = create_function_call(line(-4), value(-4).destination, value(-2).source, value(-1).arguments);
        break;
    case 82:
        result.node = create_function_call(line(-3), return_destination, value(-2).source, value(-1).arguments);
        break;
    case 83:
        result = value(-1);
        break;
    case 84:
        result.arguments = parser::ArgumentList();
        break;
    case 85:
        result.arguments = parser::ArgumentList();
        result.arguments.add(value(0).source);
        break;
    case 86:
        result.arguments.add(value(0).source);
        break;
    case 87:
        result.node = create_repeat(line(-2), value(-1).integer, nullptr, value(0).node_as<parser::ASTStatement>());
        break;
    case 88:
        result.node = create_repeat(line(-2), -1, &value(-1).identifier, value(0).node_as<parser::ASTStatement>());
        break;
    case 89:
        result.node = create_if(line(-6), value(-4).source, static_cast<std::uint8_t>(value(-3).integer), value(-2).source,
                                                   value(0).node_as<parser::ASTStatement>());
        break;
    case 90:
        result.node = create_break(line(-1));
        break;
    case 91:
        result.node = create_local_variable(line(-1), value(-1).declaration);
        break;
    case 92:
        result.node = create_declaration_with_assignment(line(-3), value(-3).declaration, value(-1).source);
        break;
    case 93:
        result.node = create_local_constant(line(-5), value(-3).identifier, value(-1).node_as<parser::ASTExpr>());
        break;
    case 100:
        result.node = set_else(value(-2).node_as<parser::ASTIfStatement>(), value(0).node_as<parser::ASTStatement>());
        break;
    case 101:
        result.node = pass_statement(value(0).node_as<parser::ASTStatement>());
        break;
    case 102:
        result.source = parser::SourceExpression();
        result.source.identifier = value(-1).identifier;
        result.source.sign = value(-2).integer;
        result.source.swizzle = value(0).swizzle;
        result.source.indexed = false;
        result.source.constant_expression = false;
        break;
    case 103:
        result.source = parser::SourceExpression();
        result.source.identifier = value(-4).identifier;
        result.source.sign = value(-5).integer;
        result.source.swizzle = value(0).swizzle;
        result.source.index = value(-2).register_index;
        result.source.indexed = true;
        result.source.constant_expression = false;
        break;
    case 104:
        result.source = parser::SourceExpression();
        result.source.identifier = empty_identifier();
        result.source.sign = value(-2).integer;
        result.source.swizzle = value(0).swizzle;
        result.source.indexed = false;
        result.source.constant_expression = true;
        result.source.constant.values = value(-1).constant.values;
        result.source.constant.scalar = value(-1).constant.scalar;
        break;
    case 107:
        result.swizzle = parse_swizzle(line(-1), value(0).identifier);
        break;
    case 108:
        result.destination = parser::DestinationExpression(value(0).identifier, 0);
        break;
    case 109:
        result.destination =
            parser::DestinationExpression(value(-2).identifier, static_cast<std::uint8_t>(parse_mask(line(-2), value(0).identifier)));
        break;
    case 112:
        result.register_index.identifier = empty_identifier();
        result.register_index.component = empty_identifier();
        result.register_index.offset = value(0).integer;
        break;
    case 113:
        result.register_index.identifier = value(-2).identifier;
        result.register_index.component = value(-1).identifier;
        result.register_index.offset = value(0).integer;
        break;
    case 115:
        result.integer = -value(0).integer;
        break;
    case 118:
        result.interpolation = {.centroid = false, .no_perspective = false};
        break;
    case 119:
        result.interpolation = {.centroid = false, .no_perspective = true};
        break;
    case 120:
        result.interpolation = {.centroid = true, .no_perspective = false};
        break;
    case 121:
        result.attribute_binding = parser::AttributeBinding();
        result.attribute_binding.parts[0] = value(0).identifier;
        result.attribute_binding.centroid = value(-1).interpolation.centroid;
        result.attribute_binding.no_perspective = value(-1).interpolation.no_perspective;
        break;
    case 122:
        result.attribute_binding = value(-2).attribute_binding;
        result.attribute_binding.parts[1] = value(0).identifier;
        result.attribute_binding.parts[2] = empty_identifier();
        result.attribute_binding.index = 0;
        result.attribute_binding.indexed = false;
        break;
    case 123:
        result.attribute_binding = value(-4).attribute_binding;
        result.attribute_binding.parts[1] = value(-2).identifier;
        result.attribute_binding.parts[2] = value(0).identifier;
        result.attribute_binding.index = 0;
        result.attribute_binding.indexed = false;
        break;
    case 124:
        result.attribute_binding = value(-5).attribute_binding;
        result.attribute_binding.parts[1] = value(-3).identifier;
        result.attribute_binding.parts[2] = empty_identifier();
        result.attribute_binding.index = value(-1).integer;
        result.attribute_binding.indexed = true;
        break;
    case 125:
        result.attribute_binding = value(-5).attribute_binding;
        result.attribute_binding.parts[1] = intern_identifier("attrib", std::strlen("attrib"));
        result.attribute_binding.parts[2] = empty_identifier();
        result.attribute_binding.index = value(-1).integer;
        result.attribute_binding.indexed = true;
        break;
    case 126:
        result.node = create_single_parameter(line(-4), value(-2).identifier, value(-1).parameter_binding);
        break;
    case 127:
        result.node = create_array_parameter(line(-7), value(-5).identifier, value(-3).array_specification.array,
                                                                value(-3).array_specification.count, value(-1).parameter_binding);
        break;
    case 128:
        result.node = create_loop_parameter(line(-4), value(-2).identifier, value(-1).parameter_binding);
        break;
    case 129:
        result.array_specification = {.count = 0, .array = false};
        break;
    case 130:
        result.array_specification = {.count = value(0).integer, .array = true};
        break;
    case 131:
        result.parameter_binding = value(0).parameter_binding;
        break;
    case 132:
        result.parameter_binding = value(-1).parameter_binding;
        break;
    case 134:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.constant.values = value(0).constant.values;
        result.parameter_binding.constant.scalar = value(0).constant.scalar;
        result.parameter_binding.binds_constant = true;
        break;
    case 135:
        result.range = parser::BindingRange();
        result.range.indexed = true;
        result.range.first = value(0).integer;
        break;
    case 136:
        result.range = parser::BindingRange();
        result.range.indexed = true;
        result.range.ranged = true;
        result.range.first = value(-2).integer;
        result.range.last = value(0).integer;
        break;
    case 137:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-5).identifier;
        result.parameter_binding.parts[1] = value(-3).identifier;
        result.parameter_binding.ranges[0] = value(-1).range;
        break;
    case 138:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-7).identifier;
        result.parameter_binding.parts[1] = value(-5).identifier;
        result.parameter_binding.ranges[0] = value(-3).range;
        result.parameter_binding.parts[2] = value(0).identifier;
        break;
    case 139:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-9).identifier;
        result.parameter_binding.parts[1] = value(-7).identifier;
        result.parameter_binding.ranges[0] = value(-5).range;
        result.parameter_binding.parts[2] = value(-2).identifier;
        result.parameter_binding.parts[3] = value(0).identifier;
        break;
    case 140:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-4).identifier;
        result.parameter_binding.parts[1] = value(-2).identifier;
        result.parameter_binding.parts[2] = value(0).identifier;
        break;
    case 141:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-7).identifier;
        result.parameter_binding.parts[1] = value(-5).identifier;
        result.parameter_binding.parts[2] = value(-3).identifier;
        result.parameter_binding.ranges[1] = value(-1).range;
        break;
    case 142:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-9).identifier;
        result.parameter_binding.parts[1] = value(-7).identifier;
        result.parameter_binding.ranges[1] = value(-3).range;
        result.parameter_binding.parts[2] = value(-5).identifier;
        result.parameter_binding.parts[3] = value(0).identifier;
        break;
    case 143:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-12).identifier;
        result.parameter_binding.parts[1] = value(-10).identifier;
        result.parameter_binding.ranges[1] = value(-6).range;
        result.parameter_binding.parts[2] = value(-8).identifier;
        result.parameter_binding.parts[3] = value(-3).identifier;
        result.parameter_binding.ranges[2] = value(-1).range;
        break;
    case 144:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-14).identifier;
        result.parameter_binding.parts[1] = value(-12).identifier;
        result.parameter_binding.ranges[1] = value(-8).range;
        result.parameter_binding.parts[2] = value(-10).identifier;
        result.parameter_binding.parts[3] = value(-5).identifier;
        result.parameter_binding.parts[4] = value(-3).identifier;
        result.parameter_binding.ranges[3] = value(-1).range;
        break;
    case 145:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-6).identifier;
        result.parameter_binding.parts[1] = value(-4).identifier;
        result.parameter_binding.parts[2] = value(-2).identifier;
        result.parameter_binding.parts[3] = value(0).identifier;
        break;
    case 146:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-9).identifier;
        result.parameter_binding.parts[1] = value(-7).identifier;
        result.parameter_binding.parts[2] = value(-5).identifier;
        result.parameter_binding.parts[3] = value(-3).identifier;
        result.parameter_binding.ranges[2] = value(-1).range;
        break;
    case 147:
        result.parameter_binding = parser::ParameterBinding();
        result.parameter_binding.parts[0] = value(-11).identifier;
        result.parameter_binding.parts[1] = value(-9).identifier;
        result.parameter_binding.parts[2] = value(-7).identifier;
        result.parameter_binding.parts[3] = value(-5).identifier;
        result.parameter_binding.parts[4] = value(-3).identifier;
        result.parameter_binding.ranges[3] = value(-1).range;
        break;
    case 148:
    case 153:
        result.constant = parser::ConstantVector(static_cast<float>(value(0).number));
        break;
    case 154:
        result.constant = parser::ConstantVector(static_cast<float>(value(-1).number), 0.0f, 0.0f, 0.0f);
        break;
    case 155:
        result.constant = parser::ConstantVector(static_cast<float>(value(-3).number), static_cast<float>(value(-1).number), 0.0f, 0.0f);
        break;
    case 156:
        result.constant = parser::ConstantVector(static_cast<float>(value(-5).number), static_cast<float>(value(-3).number),
                                                 static_cast<float>(value(-1).number), 0.0f);
        break;
    case 157:
        result.constant = parser::ConstantVector(static_cast<float>(value(-7).number), static_cast<float>(value(-5).number),
                                                 static_cast<float>(value(-3).number), static_cast<float>(value(-1).number));
        break;
    case 158: {
        auto number = value(0).number;
        if (value(-1).integer < 0) {
            number = -number;
        }
        result.number = number;
        break;
    }
    case 160:
        result.number = static_cast<double>(static_cast<float>(value(0).integer));
        break;
    case 162:
        result.integer = -1;
        break;
    case 164:
    case 165:
    case 166:
    case 167: {
        auto& binding = result.output_binding;
        binding.parts = {empty_identifier(), empty_identifier(), empty_identifier(), empty_identifier()};
        binding.centroid = false;
        binding.no_perspective = false;
        binding.index = 0;
        binding.indexed = false;
        if (rule == 164) {
            binding.parts[0] = value(-2).identifier;
            binding.parts[1] = value(0).identifier;
        } else if (rule == 165) {
            binding.centroid = value(-5).interpolation.centroid;
            binding.no_perspective = value(-5).interpolation.no_perspective;
            binding.parts[0] = value(-4).identifier;
            binding.parts[1] = value(-2).identifier;
            binding.parts[2] = value(0).identifier;
        } else if (rule == 166) {
            binding.centroid = value(-7).interpolation.centroid;
            binding.no_perspective = value(-7).interpolation.no_perspective;
            binding.parts[0] = value(-6).identifier;
            binding.parts[1] = value(-4).identifier;
            binding.parts[2] = value(-2).identifier;
            binding.parts[3] = value(0).identifier;
        } else {
            binding.centroid = value(-6).interpolation.centroid;
            binding.no_perspective = value(-6).interpolation.no_perspective;
            binding.parts[0] = value(-5).identifier;
            binding.parts[1] = value(-3).identifier;
            binding.indexed = true;
            binding.index = value(-1).integer;
        }
        break;
    }
    case 170:
        result.node = create_addition(line(-2), value(-2).node_as<parser::ASTExpr>(), value(0).node_as<parser::ASTExpr>());
        break;
    case 171:
        result.node = create_subtraction(line(-2), value(-2).node_as<parser::ASTExpr>(), value(0).node_as<parser::ASTExpr>());
        break;
    case 173:
        result.node = create_multiplication(line(-2), value(-2).node_as<parser::ASTExpr>(), value(0).node_as<parser::ASTExpr>());
        break;
    case 174:
        result.node = create_division(line(-2), value(-2).node_as<parser::ASTExpr>(), value(0).node_as<parser::ASTExpr>());
        break;
    case 176:
        result.node = create_unary_minus(line(-1), value(0).node_as<parser::ASTExpr>());
        break;
    case 179:
        result.node = create_variable_expression(line(0), value(0).identifier);
        break;
    case 180:
        result.node = value(-1).node;
        break;
    case 181:
        result.node = create_constant_expression(line(0), value(0).number);
        break;
    default:
        break;
    }
}

std::int32_t LowLevelShaderParser::combine_parameter_directions(std::int32_t line, std::int32_t first, std::int32_t second) {
    if ((first & second) != 0) {
        parser::ParserLocation const location = {.line = line, .source_index = source_index};
        record_error(&location, "Multiple parameter types, only one out of in,out,inout can be specified");
    }
    return first | second;
}

BisonResult LowLevelShaderParser::parse_low_level_grammar() {
    auto const& tables = low_level_grammar_tables();
    std :: size_t depth = 200;
    std::vector<std::int16_t> states(depth);
    std::vector<ParserValue> values(depth);
    std::vector<nlvm::ParserLocation> locations(depth);
    ParserValue token_value;
    nlvm::ParserLocation token_location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    locations[0] = token_location;
    std::size_t top = 0;
    std::int32_t state = 0;
    std::int32_t token = EMPTY_TOKEN;
    for (;;) {
        states[top] = static_cast<std::int16_t>(state);
        if (top >= depth - 1) {
            if (depth >= MAXIMUM_STACK_DEPTH) {
                report_grammar_error(&token_location, "memory exhausted");
                return BisonResult::exhausted;
            }
            depth = std::min(depth * 2, MAXIMUM_STACK_DEPTH);
            states.resize(depth);
            values.resize(depth);
            locations.resize(depth);
            if (depth <= top + 1) {
                return BisonResult::aborted;
            }
        }
        if (state == final_state) {
            return BisonResult::accepted;
        }
        std::optional<std::int32_t> table_rule;
        auto const action = std::int32_t{tables.actions[state]};
        if (action != default_action) {
            if (token == EMPTY_TOKEN) {
                token = scanner->scan();
                token_value = scanner->value;
                token_location = scanner->location;
            }
            auto symbol = END_OF_INPUT;
            if (token <= END_OF_INPUT) {
                token = END_OF_INPUT;
            } else if (token == 0x100) {
                return BisonResult::aborted;
            } else {
                symbol = token <= MAXIMUM_TOKEN ? tables.translations[token] : 2;
            }
            auto const index = action + symbol;
            if (index >= 0 && index <= LAST_TABLE_INDEX && tables.checks[index] == symbol) {
                auto const entry = std::int32_t{tables.entries[index]};
                if (entry > 0) {
                    state = entry;
                    ++top;
                    values[top] = token_value;
                    locations[top] = token_location;
                    token = EMPTY_TOKEN;
                    continue;
                }
                table_rule = -entry;
            }
        }
        auto const rule = table_rule ? *table_rule : std::int32_t{tables.default_rules[state]};
        if (!table_rule && rule == 0) {
            report_grammar_error(&token_location, "syntax error");
            return BisonResult::aborted;
        }
        auto const length = static_cast<std::size_t>(tables.rule_lengths[rule]);
        auto result = values[top + 1 - length];
        auto result_location = engine::nlvm::reduced_location(locations, top, length);
        reduce_rule(rule, result, result_location, &values[top], &locations[top]);
        auto const base = top - length;
        values[base + 1] = result;
        locations[base + 1] = result_location;
        auto const symbol = tables.rule_symbols[rule] - TOKEN_SYMBOL_COUNT;
        auto const exposed = std::int32_t{states[base]};
        auto const goto_index = tables.goto_offsets[symbol] + exposed;
        state = goto_index >= 0 && goto_index <= LAST_TABLE_INDEX && tables.checks[goto_index] == exposed ? tables.entries[goto_index]
                                                                                                          : tables.default_gotos[symbol];
        top = base + 1;
    }
}

using namespace parser;

ParserLocation LowLevelShaderParser::location_at(std::int32_t line) const {
    return {.line = line, .source_index = source_index};
}

ASTFunctionParameterList* LowLevelShaderParser::add_parameter(ASTFunctionParameterList* list, ASTFunctionParameter* parameter) {
    if (parameter == nullptr) {
        return list;
    }
    if (list == nullptr) {
        list = create_parameter_list();
    }
    list->add(parameter);
    return list;
}

void LowLevelShaderParser::add_declaration(std::int32_t line, ASTDeclaration* declaration) {
    auto const location = location_at(line);
    if (declaration == nullptr) {
        record_error(&location, "declaration is null");
        return;
    }
    if (program_root == nullptr) {
        record_error(&location, "program is null");
        return;
    }
    program_root->add(declaration);
}

ASTStatement* LowLevelShaderParser::create_add_statement(std::int32_t line, DestinationExpression const& destination, SourceExpression const& first,
                                                         SourceExpression const& second) {
    return create_two_argument(line, Opcode::add, destination, first, second);
}

ASTStatement* LowLevelShaderParser::create_subtract_statement(std::int32_t line, DestinationExpression const& destination, SourceExpression const& first,
                                                              SourceExpression const& second) {
    return create_two_argument(line, Opcode::subtract, destination, first, second);
}

ASTStatement* LowLevelShaderParser::create_multiply_statement(std::int32_t line, DestinationExpression const& destination, SourceExpression const& first,
                                                              SourceExpression const& second) {
    return create_two_argument(line, Opcode::multiply, destination, first, second);
}

ASTStatement* LowLevelShaderParser::create_set_greater_equal_statement(std::int32_t line, DestinationExpression const& destination,
                                                                       SourceExpression const& first, SourceExpression const& second) {
    return create_two_argument(line, Opcode::set_greater_equal, destination, first, second);
}

ASTStatement* LowLevelShaderParser::create_set_less_than_statement(std::int32_t line, DestinationExpression const& destination,
                                                                   SourceExpression const& first, SourceExpression const& second) {
    return create_two_argument(line, Opcode::set_less_than, destination, first, second);
}

ASTStatement* LowLevelShaderParser::set_else(ASTIfStatement* statement, ASTStatement* else_body) {
    if (statement != nullptr) {
        statement->else_body = else_body;
    }
    return statement;
}

ASTStatement* LowLevelShaderParser::pass_statement(ASTStatement* statement) {
    return statement;
}

void LowLevelShaderParser::report_grammar_error(nlvm::ParserLocation const* location, char const* message) {
    parser::ParserLocation const error_location = {.line = location->first_line, .source_index = source_index};
    record_error(&error_location, message);
}
}
