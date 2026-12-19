#include "engine/nlvm/empty_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
EmptyStmt::EmptyStmt(SourceLocation const& location) : Statement(location) {
}

bool EmptyStmt::resolve(Compiler*) {
    resolve_passed = 1;
    return true;
}

bool EmptyStmt::generate_code(Compiler*, Assembler*, std::int32_t*, std::int32_t*) {
    return resolve_passed != 0;
}

bool EmptyStmt::is_empty() const {
    return true;
}
}
