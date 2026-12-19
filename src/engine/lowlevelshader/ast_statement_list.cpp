#include "engine/lowlevelshader/ast_statement_list.hpp"

#include "engine/lowlevelshader/ast_statement.hpp"

namespace engine::lowlevelshader::parser {
void ASTStatementList::add(ASTStatement* statement) {
    statements.push_back(statement);
}

void ASTStatementList::execute(ParserTools* tools) const {
    for (auto* statement : statements) {
        if (statement != nullptr) {
            statement->execute(tools);
        }
    }
}
}
