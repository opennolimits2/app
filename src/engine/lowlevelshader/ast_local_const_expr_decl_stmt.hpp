#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTLocalConstExprDeclStmt : ASTStatement {
    char const* name = nullptr;
    ASTExpr* expression = nullptr;

    void execute(ParserTools* tools) const override;
};
}
