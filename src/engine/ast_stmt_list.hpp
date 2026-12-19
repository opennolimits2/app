#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <functional>
#include <vector>

namespace engine::pixelprocessor {
struct ParserImpl;
struct AstStmt;

struct AstStmtList : AstStmt {
    std::vector<AstStmt*> statements;

    ~AstStmtList() override;
    void emit(ParserImpl* parser, Program* program) override;
};
}
