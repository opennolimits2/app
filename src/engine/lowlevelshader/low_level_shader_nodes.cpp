#include "engine/lowlevelshader/low_level_shader_nodes.hpp"

#include "engine/lowlevelshader/ast_add_expr.hpp"
#include "engine/lowlevelshader/ast_array_param_decl.hpp"
#include "engine/lowlevelshader/ast_attrib_decl.hpp"
#include "engine/lowlevelshader/ast_block_statement.hpp"
#include "engine/lowlevelshader/ast_break_statement.hpp"
#include "engine/lowlevelshader/ast_const_expr.hpp"
#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/ast_div_expr.hpp"
#include "engine/lowlevelshader/ast_empty_statement.hpp"
#include "engine/lowlevelshader/ast_function_call_statement.hpp"
#include "engine/lowlevelshader/ast_function_decl.hpp"
#include "engine/lowlevelshader/ast_function_parameter_list.hpp"
#include "engine/lowlevelshader/ast_global_const_decl.hpp"
#include "engine/lowlevelshader/ast_global_const_expr_decl.hpp"
#include "engine/lowlevelshader/ast_global_var_decl.hpp"
#include "engine/lowlevelshader/ast_if_statement.hpp"
#include "engine/lowlevelshader/ast_local_const_expr_decl_stmt.hpp"
#include "engine/lowlevelshader/ast_local_var_decl_stmt.hpp"
#include "engine/lowlevelshader/ast_loop_param_decl.hpp"
#include "engine/lowlevelshader/ast_mad_statement.hpp"
#include "engine/lowlevelshader/ast_mul_expr.hpp"
#include "engine/lowlevelshader/ast_option_decl.hpp"
#include "engine/lowlevelshader/ast_output_decl.hpp"
#include "engine/lowlevelshader/ast_program.hpp"
#include "engine/lowlevelshader/ast_repeat_statement.hpp"
#include "engine/lowlevelshader/ast_return_statement.hpp"
#include "engine/lowlevelshader/ast_sampler_decl.hpp"
#include "engine/lowlevelshader/ast_single_param_decl.hpp"
#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/ast_statement_list.hpp"
#include "engine/lowlevelshader/ast_sub_expr.hpp"
#include "engine/lowlevelshader/ast_two_arg_statement.hpp"
#include "engine/lowlevelshader/ast_unary_minus_expr.hpp"
#include "engine/lowlevelshader/ast_var_expr.hpp"
#include "engine/lowlevelshader/astmov_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"

#include <cstdint>
#include <memory>

namespace engine::lowlevelshader {
using namespace parser;

template <typename Base>
void LowLevelShaderParser::link_object(Base& base) {
    objects.push_back(std::unique_ptr<ASTBaseObject>(&base));
}

template <typename Node>
Node* LowLevelShaderParser::create_located(ParserLocation location) {
    auto* node = new Node();
    node->location = location;
    link_object(*node);
    return node;
}

template <typename Node>
Node* LowLevelShaderParser::create_on_line(std::int32_t line) {
    return create_located<Node>(location_at(line));
}

template <typename Node>
ASTExpr* LowLevelShaderParser::create_binary_expression(std::int32_t line, ASTExpr* left, ASTExpr* right) {
    auto* node = new Node();
    node->location = location_at(line);
    node->left = left;
    node->right = right;
    link_object(*node);
    return node;
}

ASTStatement* LowLevelShaderParser::create_two_argument(std::int32_t line, Opcode opcode, DestinationExpression const& destination, SourceExpression const& first,
                                                        SourceExpression const& second) {
    auto* node = create_on_line<ASTTwoArgStatement>(line);
    node->opcode = opcode;
    node->destination = destination;
    node->first = first;
    node->second = second;
    return node;
}

ASTFunctionParameterList* LowLevelShaderParser::create_parameter_list() {
    auto* node = new ASTFunctionParameterList();
    link_object(*node);
    return node;
}

ASTFunctionParameter* LowLevelShaderParser::create_parameter(std::int32_t line, VariableDeclaration const& declaration) {
    auto* node = create_on_line<ASTFunctionParameter>(line);
    node->declaration = declaration;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_function(std::int32_t line, VariableDeclaration const& declaration, ASTFunctionParameterList* parameters,
                                                      ASTStatement* body) {
    auto* node = create_on_line<ASTFunctionDecl>(line);
    node->declaration = declaration;
    node->parameters = parameters;
    node->body = body;
    return node;
}

ASTProgram* LowLevelShaderParser::create_program() {
    auto* node = new ASTProgram();
    link_object(*node);
    program_root = node;
    return node;
}

ASTStatementList* LowLevelShaderParser::add_statement(ASTStatementList* list, ASTStatement* statement) {
    if (statement == nullptr) {
        return list;
    }
    if (list == nullptr) {
        list = create_located<ASTStatementList>(location_at(statement->location.line));
    }
    list->add(statement);
    return list;
}

ASTDeclaration* LowLevelShaderParser::create_option(std::int32_t line, char const* const& name) {
    auto* node = create_on_line<ASTOptionDecl>(line);
    node->name = name;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_sampler(std::int32_t line, VariableDeclaration const& declaration, char const* const& binding,
                                                     std::int32_t index) {
    auto* node = create_on_line<ASTSamplerDecl>(line);
    node->declaration = declaration;
    node->binding = binding;
    node->index = index;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_attribute(std::int32_t line, char const* const& name, AttributeBinding const& binding) {
    auto* node = create_on_line<ASTAttribDecl>(line);
    node->name = name;
    node->binding = binding;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_single_parameter(std::int32_t line, char const* const& name, ParameterBinding const& binding) {
    auto* node = create_on_line<ASTSingleParamDecl>(line);
    node->name = name;
    node->binding = binding;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_array_parameter(std::int32_t line, char const* const& name, bool array, std::int32_t count,
                                                             ParameterBinding const& binding) {
    auto* node = create_on_line<ASTArrayParamDecl>(line);
    node->name = name;
    node->array = array;
    node->count = count;
    node->binding = binding;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_loop_parameter(std::int32_t line, char const* const& name, ParameterBinding const& binding) {
    auto* node = create_on_line<ASTLoopParamDecl>(line);
    node->name = name;
    node->binding = binding;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_output(std::int32_t line, char const* const& name, OutputBinding const& binding) {
    auto* node = create_on_line<ASTOutputDecl>(line);
    node->name = name;
    node->binding = binding;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_global_variable(std::int32_t line, VariableDeclaration const& declaration) {
    auto* node = create_on_line<ASTGlobalVarDecl>(line);
    node->declaration = declaration;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_global_constant_vector(std::int32_t line, VariableDeclaration const& declaration,
                                                                    ConstantVector const& constant) {
    auto* node = create_on_line<ASTGlobalConstDecl>(line);
    node->declaration = declaration;
    node->constant = constant;
    return node;
}

ASTStatement* LowLevelShaderParser::create_local_variable(std::int32_t line, VariableDeclaration const& declaration) {
    auto* node = create_on_line<ASTLocalVarDeclStmt>(line);
    node->declaration = declaration;
    return node;
}

ASTStatement* LowLevelShaderParser::create_local_constant(std::int32_t line, char const* const& name, ASTExpr* expression) {
    auto* node = create_on_line<ASTLocalConstExprDeclStmt>(line);
    node->name = name;
    node->expression = expression;
    return node;
}

ASTDeclaration* LowLevelShaderParser::create_global_constant(std::int32_t line, char const* const& name, ASTExpr* expression) {
    auto* node = create_on_line<ASTGlobalConstExprDecl>(line);
    node->name = name;
    node->expression = expression;
    return node;
}

ASTExpr* LowLevelShaderParser::create_unary_minus(std::int32_t line, ASTExpr* operand) {
    auto* node = new ASTUnaryMinusExpr();
    node->location = location_at(line);
    node->operand = operand;
    link_object(*node);
    return node;
}

ASTExpr* LowLevelShaderParser::create_variable_expression(std::int32_t line, char const* const& name) {
    auto* node = new ASTVarExpr();
    node->location = location_at(line);
    node->name = name;
    link_object(*node);
    return node;
}

ASTExpr* LowLevelShaderParser::create_constant_expression(std::int32_t line, double value) {
    auto* node = new ASTConstExpr();
    node->location = location_at(line);
    node->value = value;
    link_object(*node);
    return node;
}

ASTExpr* LowLevelShaderParser::create_addition(std::int32_t line, ASTExpr* left, ASTExpr* right) {
    return create_binary_expression<ASTAddExpr>(line, left, right);
}

ASTExpr* LowLevelShaderParser::create_subtraction(std::int32_t line, ASTExpr* left, ASTExpr* right) {
    return create_binary_expression<ASTSubExpr>(line, left, right);
}

ASTExpr* LowLevelShaderParser::create_multiplication(std::int32_t line, ASTExpr* left, ASTExpr* right) {
    return create_binary_expression<ASTMulExpr>(line, left, right);
}

ASTExpr* LowLevelShaderParser::create_division(std::int32_t line, ASTExpr* left, ASTExpr* right) {
    return create_binary_expression<ASTDivExpr>(line, left, right);
}

ASTStatement* LowLevelShaderParser::create_return(std::int32_t line, SourceExpression const& expression) {
    auto* node = create_on_line<ASTReturnStatement>(line);
    node->expression = expression;
    return node;
}

ASTStatement* LowLevelShaderParser::create_move(std::int32_t line, DestinationExpression const& destination, SourceExpression const& source) {
    auto* node = create_on_line<ASTMOVStatement>(line);
    node->destination = destination;
    node->source = source;
    return node;
}

ASTStatementList* LowLevelShaderParser::create_declaration_with_assignment(std::int32_t line, VariableDeclaration const& declaration,
                                                                           SourceExpression const& source) {
    auto const location = location_at(line);
    auto* list = create_located<ASTStatementList>(location);
    auto* variable = create_located<ASTLocalVarDeclStmt>(location);
    variable->declaration = declaration;
    list->add(variable);
    DestinationExpression const destination(declaration.name, 0xf);
    auto* move = create_on_line<ASTMOVStatement>(line);
    move->destination = destination;
    move->source = source;
    list->add(move);
    return list;
}

ASTStatement* LowLevelShaderParser::create_break(std::int32_t line) {
    return create_on_line<ASTBreakStatement>(line);
}

ASTStatement* LowLevelShaderParser::create_multiply_add(std::int32_t line, bool subtract, DestinationExpression const& destination,
                                                        SourceExpression const& first, SourceExpression const& second, SourceExpression const& third) {
    auto* node = create_on_line<ASTMadStatement>(line);
    node->subtract = subtract;
    node->destination = destination;
    node->first = first;
    node->second = second;
    node->third = third;
    return node;
}

ASTStatement* LowLevelShaderParser::create_function_call(std::int32_t line, DestinationExpression const& destination, SourceExpression const& name,
                                                         ArgumentList const& arguments) {
    if (name.sign != 0 || name.indexed || name.swizzle[0] != 0 || name.identifier == empty_identifier()) {
        auto const location = location_at(line);
        record_error(&location, "Syntax error: function name expected");
        return create_on_line<ASTEmptyStatement>(line);
    }
    auto* node = create_on_line<ASTFunctionCallStatement>(line);
    node->destination = destination;
    node->function_name = name.identifier;
    node->arguments = arguments;
    return node;
}

ASTStatement* LowLevelShaderParser::create_function_call_without_result(std::int32_t line, DestinationExpression const& destination,
                                                                        char const* const& name, ArgumentList const& arguments) {
    auto* node = create_on_line<ASTFunctionCallStatement>(line);
    node->destination = destination;
    node->function_name = name;
    node->arguments = arguments;
    return node;
}

ASTStatement* LowLevelShaderParser::create_empty(std::int32_t line) {
    return create_on_line<ASTEmptyStatement>(line);
}

ASTStatement* LowLevelShaderParser::create_block(std::int32_t line, ASTStatement* body) {
    auto* node = create_on_line<ASTBlockStatement>(line);
    node->body = static_cast<ASTStatementList*>(body);
    return node;
}

ASTStatement* LowLevelShaderParser::create_repeat(std::int32_t line, std::int32_t count, char const* const* name, ASTStatement* body) {
    auto* node = create_on_line<ASTRepeatStatement>(line);
    node->count = count;
    node->register_name = empty_identifier();
    if (name != nullptr) {
        node->register_name = *name;
    }
    node->body = body;
    return node;
}

ASTStatement* LowLevelShaderParser::create_if(std::int32_t line, SourceExpression const& left, std::uint8_t comparison, SourceExpression const& right,
                                              ASTStatement* body) {
    auto* node = create_on_line<ASTIfStatement>(line);
    node->left = left;
    node->right = right;
    node->then_body = body;
    node->else_body = nullptr;
    node->comparison = comparison;
    return node;
}
}
