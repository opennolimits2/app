#pragma once

#include "engine/assign_stmt.hpp"
#include "engine/ast_object_list.hpp"
#include "engine/ast_out_reg.hpp"
#include "engine/ast_stmt_list.hpp"
#include "engine/binary_expr.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/const_expr.hpp"
#include "engine/function_expr.hpp"
#include "engine/in_reg_expr.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/parser_interface.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/pixel_processor_scanner.hpp"
#include "engine/swizzle_expr.hpp"
#include "engine/unary_expr.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::pixelprocessor {
struct ParserInterface;
struct PixelProcessorScanner;
struct AstStmt;
struct AstParamList;

struct ParserImpl : SimpleStringParser, ParserInterface {
    ~ParserImpl() override;
    PixelProcessorScanner* scanner() const override;
    void report_error(std::int32_t line, char const* message) override;
    std::int32_t full_mask() const override;
    std::int32_t parse_mask(std::int32_t line, char const* text) override;
    void set_statements(AstStmt* statements) override;
    AstOutReg* create_out_reg(std::int32_t line, std::int32_t register_index, std::int32_t mask) override;
    AssignStmt* create_assign(std::int32_t line, AstOutReg* target, char const* operation, AstExpr* expression) override;
    BinaryExpr* create_binary(std::int32_t line, char operation, AstExpr* left, AstExpr* right) override;
    UnaryExpr* create_unary(std::int32_t line, char operation, AstExpr* operand) override;
    ConstExpr* create_const(double value, std::int32_t line) override;
    InRegExpr* create_in_reg(std::int32_t line, RegisterBank source, std::int32_t index) override;
    FunctionExpr* create_function(std::int32_t line, char const* name, AstParamList* parameters) override;
    SwizzleExpr* create_swizzle(std::int32_t line, AstExpr* expression, char const* mask) override;
    AstStmtList* create_statement_list() override;
    AstStmtList* add_statement(AstStmtList* list, AstStmt* statement) override;
    AstParamList* create_parameter_list() override;
    AstParamList* add_parameter(AstParamList* list, AstExpr* parameter) override;

    AstObjectList* objects = nullptr;
    JobState* job = nullptr;
    std::unique_ptr<PixelProcessorScanner> scanner_object;
    void report_type_mismatch(std::int32_t line, char const* what, std::int32_t first, std::int32_t second);
    void report_unsupported_parameters(std::int32_t line, char const* what);

private:
    static char const* type_name(std::int32_t width);
};
}
