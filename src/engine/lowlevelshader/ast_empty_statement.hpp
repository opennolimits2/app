#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTEmptyStatement : ASTStatement {
    void execute(ParserTools* tools) const override;
};
}
