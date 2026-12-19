#include "engine/lowlevelshader/ast_block_statement.hpp"

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/ast_statement_list.hpp"

namespace engine::lowlevelshader::parser {
void ASTBlockStatement::execute(ParserTools* tools) const {
    if (body == nullptr || body->statements.empty()) {
        return;
    }
    tools->push_block_frame(location);
    body->execute(tools);
    tools->pop_block_frame(location);
}
}
