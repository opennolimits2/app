#include "engine/lowlevelshader/ast_return_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTReturnStatement::execute(ParserTools* tools) const {
    tools->compile_return(location, expression);
}
}
