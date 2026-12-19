#include "nolimits/formula_element_parser.hpp"

#include "nolimits/formula_element_parser_impl.hpp"

#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {

template <typename Node>
Node* FormulaElementObjects::add_object(FormulaObjectOwner<Node> node) {
    auto* const added = node.get();
    objects.push_back(std::move(node));
    return added;
}

FormulaElementAssignStmt* FormulaElementParserImpl::create_assign(std::int32_t line, char const* name, FormulaElementASTObject* expression) {
    auto const index = declare_symbol(line, name, true);
    if (index == -1) {
        return nullptr;
    }
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementAssignStmt>();
    node->variable_index = index;
    node->expression = expression;
    return holder->add_object(std::move(node));
}

FormulaElementSwitchStmt* FormulaElementParserImpl::create_switch(std::int32_t, FormulaElementASTObject* selector, FormulaElementCaseList* cases,
                                                                      FormulaElementASTObject* default_body) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementSwitchStmt>();
    node->selector = selector;
    node->cases = cases;
    node->default_body = default_body;
    return holder->add_object(std::move(node));
}

FormulaElementAddExpr* FormulaElementParserImpl::create_add(std::int32_t, FormulaElementASTObject* left, FormulaElementASTObject* right) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementAddExpr>();
    node->left = left;
    node->right = right;
    return holder->add_object(std::move(node));
}

FormulaElementSubExpr* FormulaElementParserImpl::create_sub(std::int32_t, FormulaElementASTObject* left, FormulaElementASTObject* right) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementSubExpr>();
    node->left = left;
    node->right = right;
    return holder->add_object(std::move(node));
}

FormulaElementMulExpr* FormulaElementParserImpl::create_mul(std::int32_t, FormulaElementASTObject* left, FormulaElementASTObject* right) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementMulExpr>();
    node->left = left;
    node->right = right;
    return holder->add_object(std::move(node));
}

FormulaElementDivExpr* FormulaElementParserImpl::create_div(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementDivExpr>();
    node->line = line;
    node->left = left;
    node->right = right;
    return holder->add_object(std::move(node));
}

FormulaElementUnaryMinusExpr* FormulaElementParserImpl::create_unary_minus(std::int32_t, FormulaElementASTObject* operand) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementUnaryMinusExpr>();
    node->operand = operand;
    return holder->add_object(std::move(node));
}

FormulaElementConstExpr* FormulaElementParserImpl::create_const(std::int32_t, double value) {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementConstExpr>();
    node->value = value;
    return holder->add_object(std::move(node));
}

FormulaElementVarExpr* FormulaElementParserImpl::create_variable(std::int32_t line, char const* name) {
    auto const index = declare_symbol(line, name, false);
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementVarExpr>();
    node->variable_index = index;
    return holder->add_object(std::move(node));
}

FormulaElementFunctionExpr* FormulaElementParserImpl::create_function(std::int32_t line, char const* name, FormulaElementParamList* parameters) {
    auto node = look_up_function(line, name, parameters);
    if (!node) {
        return nullptr;
    }
    return objects->add_object(std::move(node));
}

FormulaElementStmtList* FormulaElementParserImpl::create_statement_list() {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementStmtList>();
    node->statements = {};
    return holder->add_object(std::move(node));
}

FormulaElementParamList* FormulaElementParserImpl::create_parameter_list() {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementParamList>();
    node->parameters = {};
    return holder->add_object(std::move(node));
}

FormulaElementCaseList* FormulaElementParserImpl::create_case_list() {
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementCaseList>();
    node->cases = {};
    return holder->add_object(std::move(node));
}

FormulaElementCase* FormulaElementParserImpl::create_case(std::int32_t line, std::uint32_t low_exclusive, FormulaElementASTObject* low,
                                                              FormulaElementASTObject* high, std::uint32_t high_exclusive,
                                                              FormulaElementASTObject* body) {
    if (high == nullptr && (low_exclusive | high_exclusive) != 0) {
        auto const location = location_at(line);
        record_error(&location, "Syntax error");
        high_exclusive = false;
        low_exclusive = false;
    }
    auto* const holder = objects;
    auto node = std::make_unique<FormulaElementCase>();
    node->low = low;
    node->high = high;
    node->body = body;
    node->low_exclusive = low_exclusive;
    node->high_exclusive = high_exclusive;
    return holder->add_object(std::move(node));
}

}
