#pragma once

#include "engine/assign_stmt.hpp"
#include "engine/ast_out_reg.hpp"
#include "engine/ast_stmt_list.hpp"
#include "engine/binary_expr.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/const_expr.hpp"
#include "engine/function_expr.hpp"
#include "engine/in_reg_expr.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/swizzle_expr.hpp"
#include "engine/unary_expr.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
struct PixelProcessorScanner;
struct AstStmt;
struct AstParamList;

struct ParserInterface {
    virtual ~ParserInterface() = default;
    BisonResult parse_grammar();
    virtual PixelProcessorScanner* scanner() const = 0;
    virtual void report_error(std::int32_t line, char const* message) = 0;
    virtual void set_statements(AstStmt* statements) = 0;
    virtual std::int32_t full_mask() const = 0;
    virtual std::int32_t parse_mask(std::int32_t line, char const* text) = 0;
    virtual AstOutReg* create_out_reg(std::int32_t line, std::int32_t register_index, std::int32_t mask) = 0;
    virtual AssignStmt* create_assign(std::int32_t line, AstOutReg* target, char const* operation, AstExpr* expression) = 0;
    virtual BinaryExpr* create_binary(std::int32_t line, char operation, AstExpr* left, AstExpr* right) = 0;
    virtual UnaryExpr* create_unary(std::int32_t line, char operation, AstExpr* operand) = 0;
    virtual ConstExpr* create_const(double value, std::int32_t line) = 0;
    virtual InRegExpr* create_in_reg(std::int32_t line, RegisterBank source, std::int32_t index) = 0;
    virtual FunctionExpr* create_function(std::int32_t line, char const* name, AstParamList* parameters) = 0;
    virtual SwizzleExpr* create_swizzle(std::int32_t line, AstExpr* expression, char const* mask) = 0;
    virtual AstStmtList* create_statement_list() = 0;
    virtual AstStmtList* add_statement(AstStmtList* list, AstStmt* statement) = 0;
    virtual AstParamList* create_parameter_list() = 0;
    virtual AstParamList* add_parameter(AstParamList* list, AstExpr* parameter) = 0;
};
}
