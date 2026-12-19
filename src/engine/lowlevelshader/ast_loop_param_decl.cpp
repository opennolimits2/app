#include "engine/lowlevelshader/ast_loop_param_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTLoopParamDecl::execute(ParserTools* tools) const {
    tools->declare_loop_parameter(location, name, binding);
}
}
