#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/file_path.hpp"
#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/identifier_pool.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/shader_flag.hpp"

#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {

struct JobState;

char const* empty_interned_text();

struct ShaderDefines;

namespace lowlevelshader {

struct LowLevelShaderProgram;

}

void report_low_level_program_error(JobState& job, char const* message);

}

namespace engine {

struct ShaderPreprocessor;

}

namespace engine::lowlevelshader {

struct LowLevelShaderScanner;

}

namespace engine::nlvm {

struct ParserLocation;

}

namespace engine::lowlevelshader::parser {

struct ASTBaseObject;
struct ASTDeclaration;
struct ASTStatement;
struct ASTStatementList;
struct ASTIfStatement;
struct ASTFunctionParameter;
struct ASTFunctionParameterList;
struct ASTProgram;
struct ASTExpr;
struct ParameterDeclaration;
struct ParserValue;

}

namespace engine::lowlevelshader {

struct LowLevelShaderParser : SimpleStringParser {
    std::unique_ptr<LowLevelShaderScanner> scanner;
    std::unique_ptr<ShaderPreprocessor> preprocessor;
    IdentifierPool identifier_pool;
    std::vector<std::unique_ptr<parser::ASTBaseObject>> objects;
    parser::ASTProgram* program_root = nullptr;
    parser::DestinationExpression return_destination;
    parser::DestinationExpression void_destination;
    ProgramType program_type{};
    bool parsed = false;

    LowLevelShaderParser();
    ~LowLevelShaderParser() override;
    void add_defines(ShaderDefines const& defines);
    bool parse(ProgramType shader_type, FilePath const& path, bool dumps_program, char const* text, LowLevelShaderProgram& program);

    std::array<std::uint8_t, 4> parse_swizzle(std::int32_t line, char const* const& text);
    std::uint32_t parse_mask(std::int32_t line, char const* const& text);
    char const* intern_identifier(char const* text);
    char const* intern_identifier(std::string const& text);
    char const* intern_identifier(char const* text, std::size_t length);
    std::int32_t combine_parameter_directions(std::int32_t line, std::int32_t first, std::int32_t second);

    parser::ASTFunctionParameterList* create_parameter_list();
    parser::ASTFunctionParameter* create_parameter(std::int32_t line, parser::VariableDeclaration const& declaration);
    parser::ASTFunctionParameterList* add_parameter(parser::ASTFunctionParameterList* list, parser::ASTFunctionParameter* parameter);
    parser::ASTDeclaration* create_function(std::int32_t line, parser::VariableDeclaration const& declaration, parser::ASTFunctionParameterList* parameters,
                                           parser::ASTStatement* body);
    parser::ASTProgram* create_program();
    void add_declaration(std::int32_t line, parser::ASTDeclaration* declaration);
    parser::ASTStatementList* add_statement(parser::ASTStatementList* list, parser::ASTStatement* statement);
    parser::ASTDeclaration* create_option(std::int32_t line, char const* const& name);
    parser::ASTDeclaration* create_sampler(std::int32_t line, parser::VariableDeclaration const& declaration, char const* const& binding, std::int32_t index);
    parser::ASTDeclaration* create_attribute(std::int32_t line, char const* const& name, parser::AttributeBinding const& binding);
    parser::ASTDeclaration* create_single_parameter(std::int32_t line, char const* const& name, parser::ParameterBinding const& binding);
    parser::ASTDeclaration* create_array_parameter(std::int32_t line, char const* const& name, bool array, std::int32_t count,
                                                  parser::ParameterBinding const& binding);
    parser::ASTDeclaration* create_loop_parameter(std::int32_t line, char const* const& name, parser::ParameterBinding const& binding);
    parser::ASTDeclaration* create_output(std::int32_t line, char const* const& name, parser::OutputBinding const& binding);
    parser::ASTDeclaration* create_global_variable(std::int32_t line, parser::VariableDeclaration const& declaration);
    parser::ASTDeclaration* create_global_constant_vector(std::int32_t line, parser::VariableDeclaration const& declaration,
                                                          parser::ConstantVector const& constant);
    parser::ASTStatement* create_local_variable(std::int32_t line, parser::VariableDeclaration const& declaration);
    parser::ASTStatement* create_local_constant(std::int32_t line, char const* const& name, parser::ASTExpr* expression);
    parser::ASTDeclaration* create_global_constant(std::int32_t line, char const* const& name, parser::ASTExpr* expression);
    parser::ASTExpr* create_unary_minus(std::int32_t line, parser::ASTExpr* operand);
    parser::ASTExpr* create_variable_expression(std::int32_t line, char const* const& name);
    parser::ASTExpr* create_constant_expression(std::int32_t line, double value);
    parser::ASTExpr* create_addition(std::int32_t line, parser::ASTExpr* left, parser::ASTExpr* right);
    parser::ASTExpr* create_subtraction(std::int32_t line, parser::ASTExpr* left, parser::ASTExpr* right);
    parser::ASTExpr* create_multiplication(std::int32_t line, parser::ASTExpr* left, parser::ASTExpr* right);
    parser::ASTExpr* create_division(std::int32_t line, parser::ASTExpr* left, parser::ASTExpr* right);
    parser::ASTStatement* create_return(std::int32_t line, parser::SourceExpression const& expression);
    parser::ASTStatement* create_move(std::int32_t line, parser::DestinationExpression const& destination, parser::SourceExpression const& source);
    parser::ASTStatementList* create_declaration_with_assignment(std::int32_t line, parser::VariableDeclaration const& declaration,
                                                                 parser::SourceExpression const& source);
    parser::ASTStatement* create_add_statement(std::int32_t line, parser::DestinationExpression const& destination,
                                                           parser::SourceExpression const& first, parser::SourceExpression const& second);
    parser::ASTStatement* create_subtract_statement(std::int32_t line, parser::DestinationExpression const& destination,
                                                           parser::SourceExpression const& first, parser::SourceExpression const& second);
    parser::ASTStatement* create_multiply_statement(std::int32_t line, parser::DestinationExpression const& destination,
                                                           parser::SourceExpression const& first, parser::SourceExpression const& second);
    parser::ASTStatement* create_set_greater_equal_statement(std::int32_t line, parser::DestinationExpression const& destination,
                                                           parser::SourceExpression const& first, parser::SourceExpression const& second);
    parser::ASTStatement* create_set_less_than_statement(std::int32_t line, parser::DestinationExpression const& destination,
                                                           parser::SourceExpression const& first, parser::SourceExpression const& second);
    parser::ASTStatement* create_break(std::int32_t line);
    parser::ASTStatement* create_multiply_add(std::int32_t line, bool subtract, parser::DestinationExpression const& destination,
                                              parser::SourceExpression const& first, parser::SourceExpression const& second,
                                              parser::SourceExpression const& third);
    parser::ASTStatement* create_function_call(std::int32_t line, parser::DestinationExpression const& destination, parser::SourceExpression const& name,
                                               parser::ArgumentList const& arguments);
    parser::ASTStatement* create_function_call_without_result(std::int32_t line, parser::DestinationExpression const& destination, char const* const& name,
                                                              parser::ArgumentList const& arguments);
    parser::ASTStatement* create_empty(std::int32_t line);
    parser::ASTStatement* create_block(std::int32_t line, parser::ASTStatement* body);
    parser::ASTStatement* create_repeat(std::int32_t line, std::int32_t count, char const* const* name, parser::ASTStatement* body);
    parser::ASTStatement* create_if(std::int32_t line, parser::SourceExpression const& left, std::uint8_t comparison, parser::SourceExpression const& right,
                                    parser::ASTStatement* body);
    parser::ASTStatement* set_else(parser::ASTIfStatement* statement, parser::ASTStatement* else_body);
    parser::ASTStatement* pass_statement(parser::ASTStatement* statement);
    BisonResult parse_low_level_grammar();
    void reduce_rule(std::int32_t rule, parser::ParserValue& result, nlvm::ParserLocation& result_location, parser::ParserValue const* top,
                     nlvm::ParserLocation const* locations);
    void report_grammar_error(nlvm::ParserLocation const* location, char const* message);

    template <typename Base>
    void link_object(Base& base);
    parser::ParserLocation location_at(std::int32_t line) const;
    template <typename Node>
    Node* create_located(parser::ParserLocation location);
    template <typename Node>
    Node* create_on_line(std::int32_t line);
    template <typename Node>
    parser::ASTExpr* create_binary_expression(std::int32_t line, parser::ASTExpr* left, parser::ASTExpr* right);
    parser::ASTStatement* create_two_argument(std::int32_t line, Opcode opcode, parser::DestinationExpression const& destination,
                                              parser::SourceExpression const& first, parser::SourceExpression const& second);

private:
    struct Component {
        std::uint8_t index = 0;
        bool color = false;
    };

    static std::optional<Component> component_from_letter(char letter);
};

}
