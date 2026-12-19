#include "engine/lowlevelshader/ast_program.hpp"

#include "engine/lowlevelshader/ast_declaration.hpp"

namespace engine::lowlevelshader::parser {
void ASTProgram::add(ASTDeclaration* declaration) {
    declarations.push_back(declaration);
}
}
