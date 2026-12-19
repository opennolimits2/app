#include "engine/nlvm/default_label_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
DefaultLabelStmt::DefaultLabelStmt(SourceLocation const& location) : Statement(location) {
}

Statement* DefaultLabelStmt::query_default_label() {
    return this;
}

bool DefaultLabelStmt::generate_code(Compiler*, Assembler*, std::int32_t*, std::int32_t*) {
    return resolve_passed != 0;
}
}
