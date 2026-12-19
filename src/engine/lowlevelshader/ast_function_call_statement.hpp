#pragma once

#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTFunctionCallStatement : ASTStatement {
    DestinationExpression destination;
    char const* function_name = nullptr;
    ArgumentList arguments;

    void execute(ParserTools* tools) const override;
};
}
