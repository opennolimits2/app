#include "engine/lowlevelshader/ast_break_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTBreakStatement::execute(ParserTools* tools) const {
    tools->compile_break(location);
}
}
