#pragma once

#include "engine/ast_out_reg.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <string>

namespace engine::pixelprocessor {
struct ParserImpl;
struct AstStmt;

struct AssignStmt : AstStmt {
    AstOutReg* target = nullptr;
    AstExpr* expression = nullptr;
    std::string operation;

    void emit(ParserImpl* parser, Program* program) override;
};
}
