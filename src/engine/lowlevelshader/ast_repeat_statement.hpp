#pragma once

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
struct ASTRepeatStatement : ASTStatement {
    std::int32_t count = 0;
    char const* register_name = nullptr;
    ASTStatement* body = nullptr;

    void execute(ParserTools* tools) const override;
};
}
