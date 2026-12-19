#include "engine/nlvm/parser_context.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/additive_expression_view.hpp"
#include "engine/nlvm/array_access_expression_view.hpp"
#include "engine/nlvm/array_initializer_expression_view.hpp"
#include "engine/nlvm/array_type_expression_view.hpp"
#include "engine/nlvm/assignment_expression_view.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/bitwise_expression_view.hpp"
#include "engine/nlvm/break_stmt.hpp"
#include "engine/nlvm/case_label_stmt.hpp"
#include "engine/nlvm/cast_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/compound_stmt.hpp"
#include "engine/nlvm/conditional_expression_view.hpp"
#include "engine/nlvm/constant_bool_expression_view.hpp"
#include "engine/nlvm/constant_char_expression_view.hpp"
#include "engine/nlvm/constant_float_expression_view.hpp"
#include "engine/nlvm/constant_int_expression_view.hpp"
#include "engine/nlvm/constant_string_expression_view.hpp"
#include "engine/nlvm/continue_stmt.hpp"
#include "engine/nlvm/default_label_stmt.hpp"
#include "engine/nlvm/do_while_stmt.hpp"
#include "engine/nlvm/dot_expression_view.hpp"
#include "engine/nlvm/empty_stmt.hpp"
#include "engine/nlvm/equality_expression_view.hpp"
#include "engine/nlvm/expr_stmt.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/for_stmt.hpp"
#include "engine/nlvm/if_else_stmt.hpp"
#include "engine/nlvm/logic_and_expression_view.hpp"
#include "engine/nlvm/logic_or_expression_view.hpp"
#include "engine/nlvm/method_call_expression_view.hpp"
#include "engine/nlvm/multiplicative_expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_import_statement.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/parentheses_expression_view.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/nlvm/postfix_expression_view.hpp"
#include "engine/nlvm/prefix_expression_view.hpp"
#include "engine/nlvm/relational_expression_view.hpp"
#include "engine/nlvm/return_stmt.hpp"
#include "engine/nlvm/shift_expression_view.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/statement_list.hpp"
#include "engine/nlvm/switch_stmt.hpp"
#include "engine/nlvm/switch_stmt_list.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/symbol_expression_view.hpp"
#include "engine/nlvm/symbol_list.hpp"
#include "engine/nlvm/unary_expression_view.hpp"
#include "engine/nlvm/variable_decl_item.hpp"
#include "engine/nlvm/variable_decl_item_list.hpp"
#include "engine/nlvm/while_stmt.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
template <typename Node, typename... Arguments>
ASTObject* ParserContext::create_registered(ParserLocation const* location, Arguments... arguments) {
    return compiler->create_object<Node>(location->source_location(), arguments...);
}

ExpressionView* ParserContext::name_expression(ParserLocation const* location, Symbol* name) {
    auto const expression_location = location->source_location();
    auto const& text = name->name;
    auto const first_dot = text.find('.');
    if (first_dot == std::string::npos) {
        if (text.empty()) {
            compiler->add_internal_error("null length string", expression_location);
            return static_cast<ExpressionView*>(
                create_registered<ConstantBoolExpressionView>(location, std::uint8_t{0}));
        }
        return static_cast<ExpressionView*>(create_registered<SymbolExpressionView>(location, name));
    }
    std::vector<Symbol*> parts;
    auto position = std::string::npos;
    do {
        auto const start = position + 1;
        position = text.find('.', start);
        auto const length = position == std::string::npos ? std::string::npos : position - start;
        source->token_text = std::string(text, start, length);
        if (source->token_text.empty()) {
            compiler->add_internal_error("null length string", expression_location);
            return static_cast<ExpressionView*>(
                create_registered<ConstantBoolExpressionView>(location, std::uint8_t{0}));
        }
        parts.push_back(compiler->intern_string(source->token_text));
    } while (position != std::string::npos);
    if (parts.empty()) {
        compiler->add_internal_error("null length dot string", expression_location);
        return static_cast<ExpressionView*>(create_registered<ConstantBoolExpressionView>(location, std::uint8_t{0}));
    }
    auto* current = create_registered<SymbolExpressionView>(location, parts.front());
    for (std::size_t index = 1; index < parts.size(); ++index) {
        current = create_registered<DotExpressionView>(location, static_cast<ExpressionView*>(current), parts[index]);
    }
    return static_cast<ExpressionView*>(current);
}

ASTObject* ParserContext::empty_statement(ParserLocation const* location) {
    return create_registered<EmptyStmt>(location);
}

ASTObject* ParserContext::compound_statement(ParserLocation const* location, Statement* body) {
    return create_registered<CompoundStmt>(location, body);
}

ASTObject* ParserContext::return_statement(ParserLocation const* location, ExpressionView* value) {
    return create_registered<ReturnStmt>(location, value);
}

ASTObject* ParserContext::if_else_statement(ParserLocation const* location, ExpressionView* test, Statement* then_branch,
                                            Statement* else_branch) {
    return create_registered<IfElseStmt>(location, test, then_branch, else_branch);
}

ASTObject* ParserContext::while_statement(ParserLocation const* location, ExpressionView* test, Statement* body) {
    return create_registered<WhileStmt>(location, test, body);
}

ASTObject* ParserContext::do_while_statement(ParserLocation const* location, Statement* body, ExpressionView* test) {
    return create_registered<DoWhileStmt>(location, body, test);
}

ASTObject* ParserContext::for_statement(ParserLocation const* location, Statement* initial, ExpressionView* test, Statement* update,
                                        Statement* body) {
    return create_registered<ForStmt>(location, initial, test, update, body);
}

ASTObject* ParserContext::break_statement(ParserLocation const* location) {
    return create_registered<BreakStmt>(location);
}

ASTObject* ParserContext::continue_statement(ParserLocation const* location) {
    return create_registered<ContinueStmt>(location);
}

ASTObject* ParserContext::expression_statement(ParserLocation const* location, ExpressionView* expression) {
    return create_registered<ExprStmt>(location, expression);
}

ASTObject* ParserContext::switch_statement(ParserLocation const* location, ExpressionView* selector, Statement* body) {
    auto* const list = static_cast<SwitchStmtList*>(create_registered<SwitchStmtList>(location));
    if (body != nullptr) {
        auto* const compound = dynamic_cast<CompoundStmt*>(body);
        if (compound != nullptr) {
            auto* const inner = static_cast<StatementList*>(compound->body);
            if (inner != nullptr && static_cast<std::int32_t>(inner->statements.size()) >= 1) {
                auto const count = static_cast<std::uint32_t>(inner->statements.size());
                for (std::uint64_t index = 0; index != count; ++index) {
                    auto const size = inner->statements.size();
                    ASSERT_VECTOR_INDEX(index, size);
                    list->add_statement(inner->statements[index]);
                }
            }
        }
    }
    return create_registered<SwitchStmt>(location, selector, list);
}

ASTObject* ParserContext::statement_list(ParserLocation const* location) {
    return create_registered<StatementList>(location);
}

ASTObject* ParserContext::case_label(ParserLocation const* location, ExpressionView* label) {
    return create_registered<CaseLabelStmt>(location, label);
}

ASTObject* ParserContext::default_label(ParserLocation const* location) {
    return create_registered<DefaultLabelStmt>(location);
}

ASTObject* ParserContext::assignment_expression(ParserLocation const* location, AssignmentOperation operation, ExpressionView* target,
                                                ExpressionView* value) {
    return create_registered<AssignmentExpressionView>(location, operation, target, value);
}

ASTObject* ParserContext::logic_or_expression(ParserLocation const* location, ExpressionView* left, ExpressionView* right) {
    return create_registered<LogicOrExpressionView>(location, left, right);
}

ASTObject* ParserContext::logic_and_expression(ParserLocation const* location, ExpressionView* left, ExpressionView* right) {
    return create_registered<LogicAndExpressionView>(location, left, right);
}

ASTObject* ParserContext::equality_expression(ParserLocation const* location, EqualityOperation operation, ExpressionView* left,
                                              ExpressionView* right) {
    return create_registered<EqualityExpressionView>(location, operation, left, right);
}

ASTObject* ParserContext::relational_expression(ParserLocation const* location, RelationalOperation operation, ExpressionView* left,
                                                ExpressionView* right) {
    return create_registered<RelationalExpressionView>(location, operation, left, right);
}

ASTObject* ParserContext::additive_expression(ParserLocation const* location, AdditiveOperation operation, ExpressionView* left,
                                              ExpressionView* right) {
    return create_registered<AdditiveExpressionView>(location, operation, left, right);
}

ASTObject* ParserContext::multiplicative_expression(ParserLocation const* location, MultiplicativeOperation operation, ExpressionView* left,
                                                    ExpressionView* right) {
    return create_registered<MultiplicativeExpressionView>(location, operation, left, right);
}

ASTObject* ParserContext::unary_expression(ParserLocation const* location, UnaryOperation operation, ExpressionView* operand) {
    return create_registered<UnaryExpressionView>(location, operation, operand);
}

ASTObject* ParserContext::constant_bool_expression(ParserLocation const* location, std::uint8_t value) {
    return create_registered<ConstantBoolExpressionView>(location, value);
}

ASTObject* ParserContext::dot_expression(ParserLocation const* location, ExpressionView* object, Symbol* member_name) {
    return create_registered<DotExpressionView>(location, object, member_name);
}

ASTObject* ParserContext::decimal_constant_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantIntExpressionView>(location, std::int32_t{10}, text);
}

ASTObject* ParserContext::hexadecimal_constant_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantIntExpressionView>(location, std::int32_t{16}, text);
}

ASTObject* ParserContext::octal_constant_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantIntExpressionView>(location, std::int32_t{8}, text);
}

ASTObject* ParserContext::constant_float_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantFloatExpressionView>(location, text);
}

ASTObject* ParserContext::constant_char_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantCharExpressionView>(location, text);
}

ASTObject* ParserContext::constant_string_expression(ParserLocation const* location, Symbol* text) {
    return create_registered<ConstantStringExpressionView>(location, text);
}

ASTObject* ParserContext::prefix_expression(ParserLocation const* location, IncrementOperation operation, ExpressionView* operand) {
    return create_registered<PrefixExpressionView>(location, operation, operand);
}

ASTObject* ParserContext::postfix_expression(ParserLocation const* location, ExpressionView* operand, IncrementOperation operation) {
    return create_registered<PostfixExpressionView>(location, operand, operation);
}

ASTObject* ParserContext::parentheses_expression(ParserLocation const* location, ExpressionView* inner) {
    return create_registered<ParenthesesExpressionView>(location, inner);
}

ASTObject* ParserContext::shift_expression(ParserLocation const* location, ExpressionView* left, ShiftOperation operation,
                                           ExpressionView* right) {
    return create_registered<ShiftExpressionView>(location, left, operation, right);
}

ASTObject* ParserContext::bitwise_expression(ParserLocation const* location, ExpressionView* left, BitwiseOperation operation,
                                             ExpressionView* right) {
    return create_registered<BitwiseExpressionView>(location, left, operation, right);
}

ASTObject* ParserContext::conditional_expression(ParserLocation const* location, ExpressionView* condition, ExpressionView* then_value,
                                                 ExpressionView* else_value) {
    return create_registered<ConditionalExpressionView>(location, condition, then_value, else_value);
}

ASTObject* ParserContext::method_call_expression(ParserLocation const* location, ExpressionView* target,
                                                 ExpressionListView const* arguments) {
    return create_registered<MethodCallExpressionView>(location, target, arguments);
}

ASTObject* ParserContext::cast_expression(ParserLocation const* location, ExpressionView* type, ExpressionView* operand) {
    return create_registered<CastExpressionView>(location, type, operand);
}

ASTObject* ParserContext::array_access_expression(ParserLocation const* location, ExpressionView* array, ExpressionView* index) {
    return create_registered<ArrayAccessExpressionView>(location, array, index);
}

ASTObject* ParserContext::array_initializer_expression(ParserLocation const* location, ExpressionView* first_element) {
    return create_registered<ArrayInitializerExpressionView>(location, first_element);
}

ASTObject* ParserContext::array_type_expression(ParserLocation const* location, ExpressionView* element_type, std::int32_t dimensions) {
    return create_registered<ArrayTypeExpressionView>(location, element_type, dimensions);
}

ASTObject* ParserContext::variable_declaration_item(ParserLocation const* location, Symbol* name, std::int32_t dimensions,
                                                    ASTObject* initializer) {
    return create_registered<VariableDeclItem>(location, name, dimensions, initializer);
}

ASTObject* ParserContext::variable_declaration_item_list(ParserLocation const* location) {
    return create_registered<VariableDeclItemList>(location);
}

ASTObject* ParserContext::symbol_list(ParserLocation const* location) {
    return create_registered<SymbolList>(location);
}
}
