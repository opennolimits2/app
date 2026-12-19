#include "engine/lowlevelshader/ast_global_const_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTGlobalConstDecl::execute(ParserTools* tools) const {
    tools->declare_global_constant_vector(location, declaration, constant);
}
}
