#include "engine/lowlevelshader/ast_array_param_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTArrayParamDecl::execute(ParserTools* tools) const {
    tools->declare_array_parameter(location, name, array, count, binding);
}
}
