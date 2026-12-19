#include "engine/lowlevelshader/ast_sampler_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTSamplerDecl::execute(ParserTools* tools) const {
    tools->declare_sampler(location, declaration, binding, index);
}
}
