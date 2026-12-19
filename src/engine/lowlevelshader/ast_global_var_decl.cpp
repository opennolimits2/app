#include "engine/lowlevelshader/ast_global_var_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTGlobalVarDecl::execute(ParserTools* tools) const {
    tools->declare_global_variable(location, declaration);
}
}
