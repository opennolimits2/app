#include "engine/lowlevelshader/ast_two_arg_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTTwoArgStatement::execute(ParserTools* tools) const {
    tools->compile_two_operands(location, opcode, destination, first, second, 0, 0, 0);
}
}
