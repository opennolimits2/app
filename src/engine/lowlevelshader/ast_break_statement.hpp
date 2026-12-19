#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTBreakStatement : ASTStatement {
    void execute(ParserTools* tools) const override;
};
}
