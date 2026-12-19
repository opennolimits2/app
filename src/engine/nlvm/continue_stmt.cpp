#include "engine/nlvm/continue_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
ContinueStmt::ContinueStmt(SourceLocation const& location) : Statement(location) {
    contains_break = true;
}

bool ContinueStmt::breaks_before_assignment(Compiler const*, DeclarationView const*) const {
    return true;
}

bool ContinueStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    if (compiler->loop_depth != 0) {
        resolve_passed = 1;
        return true;
    }
    compiler->add_error(CompilerMessageCode::continue_outside_loop, nullptr, location);
    return resolve_passed != 0;
}

bool ContinueStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const location = this->location;
    if (*second_label == 0) {
        compiler->add_internal_error("illegal continue label", location);
        return false;
    }
    assembler->add_jump_command(*second_label, IntermediateOpCode::jump, "continue", location);
    return true;
}
}
