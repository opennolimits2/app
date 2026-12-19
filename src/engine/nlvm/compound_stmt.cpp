#include "engine/nlvm/compound_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
CompoundStmt::CompoundStmt(SourceLocation const& location, Statement* body_statement) : Statement(location) {
    body = body_statement;
    if (body_statement != nullptr) {
        body_statement->parent = this;
    }
}

bool CompoundStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (body == nullptr) {
        return false;
    }
    return body->assigns_definitely(compiler, variable);
}

bool CompoundStmt::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    if (body == nullptr) {
        return false;
    }
    return body->assigns_possibly(compiler, variable);
}

bool CompoundStmt::breaks_before_assignment(Compiler const* compiler, DeclarationView const* variable) const {
    if (body == nullptr) {
        return false;
    }
    return body->breaks_before_assignment(compiler, variable);
}

bool CompoundStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    completes_abruptly = false;
    if (body == nullptr) {
        resolve_passed = 1;
        return resolve_passed != 0;
    }
    auto const contains_declaration = body->contains_declaration;
    if (contains_declaration) {
        compiler->push_local_frame_definition();
    }
    if (body->resolve(compiler)) {
        resolve_passed = 1;
    }
    completes_abruptly = body->completes_abruptly;
    contains_break = body->contains_break;
    if (contains_declaration) {
        compiler->pop_local_frame_definition();
    }
    return resolve_passed != 0;
}

bool CompoundStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    if (body == nullptr) {
        return true;
    }
    return body->generate_code(compiler, assembler, first_label, second_label);
}

bool CompoundStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    if (body == nullptr) {
        *call_count = {};
        return true;
    }
    return body->resolve_body_calls(compiler, is_constructor, static_cast<std::int32_t>(static_cast<std::uint32_t>(depth) + 1),
                                    call_count);
}

bool CompoundStmt::is_empty() const {
    if (body == nullptr) {
        return true;
    }
    return body->is_empty();
}
}
