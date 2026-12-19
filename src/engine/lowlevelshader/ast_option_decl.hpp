#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTOptionDecl : ASTDeclaration {
    char const* name = nullptr;

    void execute(ParserTools* tools) const override;
};
}
