#include "engine/lowlevelshader/ast_function_call_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTFunctionCallStatement::execute(ParserTools* tools) const {
    tools->compile_function_call(location, destination, function_name, arguments);
}
}
