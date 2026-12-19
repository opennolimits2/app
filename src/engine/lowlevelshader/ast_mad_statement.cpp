#include "engine/lowlevelshader/ast_mad_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTMadStatement::execute(ParserTools* tools) const {
    tools->compile_multiply_add(location, subtract, destination, first, second, third);
}
}
