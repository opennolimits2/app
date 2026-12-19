#include "engine/lowlevelshader/ast_function_decl.hpp"

#include "engine/lowlevelshader/ast_function_parameter_list.hpp"
#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_nodes.hpp"

namespace engine::lowlevelshader::parser {
void ASTFunctionDecl::execute(ParserTools* tools) const {
    tools->begin_function(location, declaration);
    if (parameters != nullptr) {
        for (auto const* parameter : parameters->parameters) {
            tools->declare_function_parameter(parameter->location, parameter->declaration);
        }
    }
    if (body != nullptr) {
        body->execute(tools);
    }
    tools->end_function();
}
}
