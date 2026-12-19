#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTDeclaration : ASTBaseObjectWithLocation {
    virtual void execute(ParserTools* tools) const = 0;
};
}
