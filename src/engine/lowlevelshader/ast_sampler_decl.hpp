#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
struct ASTSamplerDecl : ASTDeclaration {
    VariableDeclaration declaration;
    char const* binding = nullptr;
    std::int32_t index = 0;

    void execute(ParserTools* tools) const override;
};
}
