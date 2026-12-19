#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTGlobalConstExprDecl : ASTDeclaration {
    char const* name = nullptr;
    ASTExpr* expression = nullptr;

    void execute(ParserTools* tools) const override;
};
}
