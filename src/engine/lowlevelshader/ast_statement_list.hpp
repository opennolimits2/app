#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <vector>

namespace engine::lowlevelshader::parser {
struct ASTStatementList : ASTStatement {
    std::vector<ASTStatement*> statements;

    void add(ASTStatement* statement);
    void execute(ParserTools* tools) const override;
};
}
