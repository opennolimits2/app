#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/job_state.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "nolimits/formula_element_add_expr.hpp"
#include "nolimits/formula_element_assign_stmt.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_case_list.hpp"
#include "nolimits/formula_element_const_expr.hpp"
#include "nolimits/formula_element_div_expr.hpp"
#include "nolimits/formula_element_function_expr.hpp"
#include "nolimits/formula_element_mul_expr.hpp"
#include "nolimits/formula_element_param_list.hpp"
#include "nolimits/formula_element_parser_interface.hpp"
#include "nolimits/formula_element_scanner.hpp"
#include "nolimits/formula_element_stmt_list.hpp"
#include "nolimits/formula_element_sub_expr.hpp"
#include "nolimits/formula_element_switch_stmt.hpp"
#include "nolimits/formula_element_unary_minus_expr.hpp"
#include "nolimits/formula_element_var_expr.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct FormulaElementParserInterface;

struct FormulaElementParserImpl : engine::SimpleStringParser, FormulaElementParserInterface {
    ~FormulaElementParserImpl() override;
    FormulaElementScanner* scanner() const override;
    void report_error(std::int32_t line, char const* message) override;
    void set_statements(FormulaElementASTObject* statements) override;
    FormulaElementAssignStmt* create_assign(std::int32_t line, char const* name, FormulaElementASTObject* expression) override;
    FormulaElementSwitchStmt* create_switch(std::int32_t line, FormulaElementASTObject* selector, FormulaElementCaseList* cases,
                                              FormulaElementASTObject* default_body) override;
    FormulaElementAddExpr* create_add(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) override;
    FormulaElementSubExpr* create_sub(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) override;
    FormulaElementMulExpr* create_mul(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) override;
    FormulaElementDivExpr* create_div(std::int32_t line, FormulaElementASTObject* left, FormulaElementASTObject* right) override;
    FormulaElementUnaryMinusExpr* create_unary_minus(std::int32_t line, FormulaElementASTObject* operand) override;
    FormulaElementConstExpr* create_const(std::int32_t line, double value) override;
    FormulaElementVarExpr* create_variable(std::int32_t line, char const* name) override;
    FormulaElementFunctionExpr* create_function(std::int32_t line, char const* name, FormulaElementParamList* parameters) override;
    FormulaElementStmtList* create_statement_list() override;
    FormulaElementStmtList* add_statement(FormulaElementASTObject* statement, FormulaElementStmtList* list) override;
    FormulaElementParamList* create_parameter_list() override;
    FormulaElementParamList* add_parameter(FormulaElementASTObject* parameter, FormulaElementParamList* list) override;
    FormulaElementCaseList* create_case_list() override;
    FormulaElementCaseList* add_case(FormulaElementCase* entry, FormulaElementCaseList* list) override;
    FormulaElementCase* create_case(std::int32_t line, std::uint32_t low_exclusive, FormulaElementASTObject* low, FormulaElementASTObject* high,
                                      std::uint32_t high_exclusive, FormulaElementASTObject* body) override;

    std::int32_t declare_symbol(std::int32_t line, char const* name, bool assigns);
    FormulaObjectOwner<FormulaElementFunctionExpr> look_up_function(std::int32_t line, char const* name, FormulaElementParamList* parameters);

    engine::JobState* job = nullptr;
    FormulaElementObjects* objects = nullptr;
    FormulaSymbolTable* symbol_table = nullptr;
    std::unique_ptr<FormulaElementScanner> scanner_object;
    engine::lowlevelshader::parser::ParserLocation location_at(std::int32_t line) const;
};
}
