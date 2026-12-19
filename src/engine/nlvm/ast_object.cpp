#include "engine/nlvm/ast_object.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

namespace engine::nlvm {
bool ASTObject::assigns_definitely(Compiler const*, DeclarationView const*) const {
    return false;
}

bool ASTObject::assigns_possibly(Compiler const*, DeclarationView const*) const {
    return false;
}
}
