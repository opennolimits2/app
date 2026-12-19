#include "engine/lowlevelshader/astmov_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTMOVStatement::execute(ParserTools* tools) const {
    tools->compile_move(location, destination, source);
}
}
