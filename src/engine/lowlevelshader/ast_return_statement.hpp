#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTReturnStatement : ASTStatement {
    SourceExpression expression;

    void execute(ParserTools* tools) const override;
};
}
