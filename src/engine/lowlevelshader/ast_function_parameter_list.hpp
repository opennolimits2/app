#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_nodes.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <vector>

namespace engine::lowlevelshader::parser {
struct ASTFunctionParameterList : ASTBaseObject {
    std::vector<ASTFunctionParameter*> parameters;

    void add(ASTFunctionParameter* parameter);
};
}
