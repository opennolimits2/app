#include "engine/nlvm/statement_list.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
StatementList::StatementList(SourceLocation const& location) : Statement(location) {
}

bool StatementList::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    for (auto* const child : statements) {
        if (child->breaks_before_assignment(compiler, variable)) {
            return false;
        }
        if (child->assigns_definitely(compiler, variable)) {
            return true;
        }
    }
    return false;
}

bool StatementList::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    for (auto* const child : statements) {
        if (child->assigns_possibly(compiler, variable)) {
            return true;
        }
        if (child->contains_break) {
            return false;
        }
    }
    return false;
}

bool StatementList::breaks_before_assignment(Compiler const* compiler, DeclarationView const* variable) const {
    for (auto* const child : statements) {
        if (child->breaks_before_assignment(compiler, variable)) {
            return true;
        }
        if (child->assigns_definitely(compiler, variable)) {
            return false;
        }
    }
    return false;
}

bool StatementList::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    resolve_passed = 1;
    completes_abruptly = false;
    contains_break = false;
    if (statements.empty()) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto previous_ended = false;
    auto reported = false;
    for (auto* const child : statements) {
        if (!child->resolve(compiler)) {
            resolve_passed = 0;
        }
        if (previous_ended) {
            if (child->query_case_label() != nullptr) {
                previous_ended = false;
            } else {
                auto* const default_label = child->query_default_label();
                previous_ended = default_label == nullptr;
                if (default_label == nullptr && !reported) {
                    compiler->add_error(CompilerMessageCode::unreachable_statement, nullptr, child->location);
                    resolve_passed = 0;
                    previous_ended = true;
                    reported = true;
                }
            }
        }
        if (!completes_abruptly) {
            if (child->contains_break) {
                contains_break = true;
            }
            if (child->completes_abruptly && !contains_break) {
                completes_abruptly = true;
            }
        }
        if (child->contains_break || child->completes_abruptly) {
            previous_ended = true;
        }
    }
    return resolve_passed != 0;
}

bool StatementList::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    auto generated = true;
    for (auto* const child : statements) {
        generated = child->generate_code(compiler, assembler, first_label, second_label) && generated;
    }
    return generated;
}

bool StatementList::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    return resolve_statements_body_calls(statements, compiler, is_constructor, depth, call_count);
}

bool StatementList::is_empty() const {
    for (auto* const child : statements) {
        if (!child->is_empty()) {
            return false;
        }
    }
    return true;
}

void StatementList::prepend_statement(Statement* child) {
    statements.insert(statements.begin(), child);
    child->parent = this;
    if (child->contains_declaration) {
        contains_declaration = true;
    }
}
}
