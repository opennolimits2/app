#pragma once

#include "engine/bison_grammar.hpp"
#include "nolimits/formula_element_add_expr.hpp"
#include "nolimits/formula_element_assign_stmt.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_case_list.hpp"
#include "nolimits/formula_element_const_expr.hpp"
#include "nolimits/formula_element_div_expr.hpp"
#include "nolimits/formula_element_function_expr.hpp"
#include "nolimits/formula_element_mul_expr.hpp"
#include "nolimits/formula_element_param_list.hpp"
#include "nolimits/formula_element_scanner.hpp"
#include "nolimits/formula_element_stmt_list.hpp"
#include "nolimits/formula_element_sub_expr.hpp"
#include "nolimits/formula_element_switch_stmt.hpp"
#include "nolimits/formula_element_unary_minus_expr.hpp"
#include "nolimits/formula_element_var_expr.hpp"

#include <cstdint>

namespace nolimits {
struct FormulaElementParserInterface {
    virtual ~FormulaElementParserInterface() = default;
    virtual FormulaElementScanner* scanner() const = 0;
    virtual void report_error(std::int32_t line, char const* message) = 0;
    virtual void set_statements(FormulaElementASTObject* statements) = 0;
    virtual FormulaElementAssignStmt* create_assign(std::int32_t line, char const* name, FormulaElementASTObject* expression) = 0;
    virtual FormulaElementSwitchStmt* create_switch(std::int32_t line, FormulaElementASTObject* selector, FormulaElementCaseList* cases,
                                                      FormulaElementASTObject* default_body) = 0;
    virtual FormulaElementAddExpr* create_add(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) = 0;
    virtual FormulaElementSubExpr* create_sub(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) = 0;
    virtual FormulaElementMulExpr* create_mul(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) = 0;
    virtual FormulaElementDivExpr* create_div(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) = 0;
    virtual FormulaElementUnaryMinusExpr* create_unary_minus(std::int32_t line, FormulaElementASTObject* operand) = 0;
    virtual FormulaElementConstExpr* create_const(std::int32_t line, double value) = 0;
    virtual FormulaElementVarExpr* create_variable(std::int32_t line, char const* name) = 0;
    virtual FormulaElementFunctionExpr* create_function(std::int32_t line, char const* name, FormulaElementParamList* parameters) = 0;
    virtual FormulaElementStmtList* create_statement_list() = 0;
    virtual FormulaElementStmtList* add_statement(FormulaElementASTObject* statement, FormulaElementStmtList* list) = 0;
    virtual FormulaElementParamList* create_parameter_list() = 0;
    virtual FormulaElementParamList* add_parameter(FormulaElementASTObject* parameter, FormulaElementParamList* list) = 0;
    virtual FormulaElementCaseList* create_case_list() = 0;
    virtual FormulaElementCaseList* add_case(FormulaElementCase* entry, FormulaElementCaseList* list) = 0;
    virtual FormulaElementCase* create_case(std::int32_t line, std::uint32_t low_exclusive, FormulaElementASTObject* low, FormulaElementASTObject* high,
                                              std::uint32_t high_exclusive, FormulaElementASTObject* body) = 0;

    engine::BisonResult parse_grammar();
};
}
