#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <vector>

namespace engine::lowlevelshader::parser {
struct ASTProgram : ASTBaseObject {
    std::vector<ASTDeclaration*> declarations;

    void add(ASTDeclaration* declaration);
};
}
