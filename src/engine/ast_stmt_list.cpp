#include "engine/ast_stmt_list.hpp"

#include "engine/parser_impl.hpp"
#include "engine/pixel_processor.hpp"

#include <string>

namespace engine::pixelprocessor {
AstStmtList::~AstStmtList() = default;

void AstStmtList::emit(ParserImpl* parser, Program* program) {
    for (auto* const statement : statements) {
        statement->emit(parser, program);
    }
}
}
