#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTAttribDecl : ASTDeclaration {
    char const* name = nullptr;
    AttributeBinding binding;

    void execute(ParserTools* tools) const override;
};
}
