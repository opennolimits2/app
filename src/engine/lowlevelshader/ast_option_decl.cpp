#include "engine/lowlevelshader/ast_option_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTOptionDecl::execute(ParserTools* tools) const {
    tools->declare_option(location, name);
}
}
