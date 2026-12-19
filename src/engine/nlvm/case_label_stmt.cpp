#include "engine/nlvm/case_label_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
CaseLabelStmt::CaseLabelStmt(SourceLocation const& location, ExpressionView* label_expression) : Statement(location) {
    expression = label_expression;
}

Statement* CaseLabelStmt::query_case_label() {
    return this;
}

bool CaseLabelStmt::generate_code(Compiler*, Assembler*, std::int32_t*, std::int32_t*) {
    return resolve_passed != 0;
}
}
