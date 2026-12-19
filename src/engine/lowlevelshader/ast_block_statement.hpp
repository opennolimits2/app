#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/ast_statement_list.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTBlockStatement : ASTStatement {
    ASTStatementList* body = nullptr;

    void execute(ParserTools* tools) const override;
};
}
