#include "engine/lowlevelshader/ast_local_var_decl_stmt.hpp"

namespace engine::lowlevelshader::parser {
void ASTLocalVarDeclStmt::execute(ParserTools* tools) const {
    tools->declare_local_variable(location, declaration);
}
}
