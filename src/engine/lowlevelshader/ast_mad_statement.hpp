#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
struct ASTMadStatement : ASTStatement {
    bool subtract = false;
    DestinationExpression destination;
    SourceExpression first;
    SourceExpression second;
    SourceExpression third;

    void execute(ParserTools* tools) const override;
};
}
