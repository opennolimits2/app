#include "engine/lowlevelshader/ast_attrib_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTAttribDecl::execute(ParserTools* tools) const {
    tools->declare_attribute(location, name, binding);
}
}
