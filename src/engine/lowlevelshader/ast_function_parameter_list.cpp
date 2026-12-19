#include "engine/lowlevelshader/ast_function_parameter_list.hpp"

#include "engine/lowlevelshader/low_level_shader_nodes.hpp"

namespace engine::lowlevelshader::parser {
void ASTFunctionParameterList::add(ASTFunctionParameter* parameter) {
    parameters.push_back(parameter);
}
}
