#include "engine/lowlevelshader/ast_output_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTOutputDecl::execute(ParserTools* tools) const {
    tools->declare_output(location, name, binding);
}
}
