#include "engine/lowlevelshader/ast_single_param_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTSingleParamDecl::execute(ParserTools* tools) const {
    tools->declare_parameter(location, name, binding);
}
}
