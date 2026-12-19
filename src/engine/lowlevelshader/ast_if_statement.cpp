#include "engine/lowlevelshader/ast_if_statement.hpp"

#include "engine/lowlevelshader/ast_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTIfStatement::execute(ParserTools* tools) const {
    tools->begin_if(location, left, comparison, right);
    if (then_body != nullptr) {
        then_body->execute(tools);
    }
    if (else_body != nullptr) {
        tools->begin_else(location);
        else_body->execute(tools);
    }
    tools->end_if(location);
}
}
