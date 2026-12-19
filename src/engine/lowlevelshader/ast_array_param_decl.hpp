#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
struct ASTArrayParamDecl : ASTDeclaration {
    char const* name = nullptr;
    bool array = false;
    std::int32_t count = 0;
    ParameterBinding binding;

    void execute(ParserTools* tools) const override;
};
}
