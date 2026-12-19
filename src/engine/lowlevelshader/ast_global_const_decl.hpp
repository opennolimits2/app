#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTGlobalConstDecl : ASTDeclaration {
    VariableDeclaration declaration;
    ConstantVector constant;

    void execute(ParserTools* tools) const override;
};
}
