#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
struct ASTIfStatement : ASTStatement {
    SourceExpression left;
    SourceExpression right;
    ASTStatement* then_body = nullptr;
    ASTStatement* else_body = nullptr;
    std::uint8_t comparison = 0;

    void execute(ParserTools* tools) const override;
};
}
