#include "engine/nlvm/break_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
BreakStmt::BreakStmt(SourceLocation const& location) : Statement(location) {
    contains_break = true;
}

Statement* BreakStmt::query_break() {
    return this;
}

bool BreakStmt::breaks_before_assignment(Compiler const*, DeclarationView const*) const {
    return true;
}

bool BreakStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    if ((static_cast<std::uint32_t>(compiler->loop_depth) | static_cast<std::uint32_t>(compiler->switch_depth)) == 0) {
        compiler->add_error(CompilerMessageCode::break_outside_loop, nullptr, location);
        return resolve_passed != 0;
    }
    resolve_passed = 1;
    return true;
}

bool BreakStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const location = this->location;
    auto const label = static_cast<std::uint32_t>(*first_label);
    auto const illegal = label == 0 || static_cast<std::uint32_t>(assembler->label_count) < label;
    if (illegal) {
        compiler->add_internal_error("illegal break label", location);
        return false;
    }
    assembler->add_jump_command(*first_label, IntermediateOpCode::jump, "break", location);
    return true;
}
}
