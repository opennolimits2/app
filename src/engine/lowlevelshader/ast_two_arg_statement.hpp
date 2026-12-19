#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTTwoArgStatement : ASTStatement {
    Opcode opcode = Opcode::none;
    DestinationExpression destination;
    SourceExpression first;
    SourceExpression second;

    void execute(ParserTools* tools) const override;
};
}
