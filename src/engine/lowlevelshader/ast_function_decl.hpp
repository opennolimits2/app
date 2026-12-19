#pragma once

#include "engine/lowlevelshader/ast_declaration.hpp"
#include "engine/lowlevelshader/ast_function_parameter_list.hpp"
#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

namespace engine::lowlevelshader::parser {
struct ASTFunctionDecl : ASTDeclaration {
    VariableDeclaration declaration;
    ASTFunctionParameterList* parameters = nullptr;
    ASTStatement* body = nullptr;

    void execute(ParserTools* tools) const override;
};
}
