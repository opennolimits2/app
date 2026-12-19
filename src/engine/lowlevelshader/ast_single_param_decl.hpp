#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTSingleParamDecl : ASTDeclaration {
    char const* name = nullptr;
    ParameterBinding binding;

    void execute(ParserTools* tools) const override;
};
}
