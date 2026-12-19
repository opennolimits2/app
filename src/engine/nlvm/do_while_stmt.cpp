#include "engine/nlvm/do_while_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
DoWhileStmt::DoWhileStmt(SourceLocation const& location, Statement* loop_body, ExpressionView* test) : Statement(location) {
    body = loop_body;
    condition = test;
    if (loop_body != nullptr) {
        loop_body->parent = this;
    }
}

bool DoWhileStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (body->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (body->breaks_before_assignment(compiler, variable)) {
        return false;
    }
    return condition->assigns_definitely(compiler, variable);
}

bool DoWhileStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    compiler->push_flow_scope();
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) + 1);
    auto const body_resolved = body->resolve(compiler);
    auto const condition_resolved = condition->check_rvalue(compiler);
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) - 1);
    if (body_resolved && condition_resolved) {
        if (condition->value_type.single_descriptor_character() != 'Z') {
            compiler->add_boolean_mismatch_error(condition);
        } else {
            resolve_passed = 1;
        }
    }
    completes_abruptly = body->completes_abruptly;
    compiler->pop_flow_scope();
    compiler->register_flow_object(this);
    return resolve_passed != 0;
}

bool DoWhileStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    std::int32_t top_label = static_cast<std::int32_t>(static_cast<std::uint32_t>(assembler->label_count) + 1);
    assembler->label_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(assembler->label_count) + 2);
    std::int32_t exit_label = assembler->label_count;
    auto const location = this->location;
    assembler->add_jump_command(top_label, IntermediateOpCode::label, nullptr, location);
    auto generated = true;
    if (body != nullptr) {
        generated = body->generate_code(compiler, assembler, &exit_label, &top_label);
    }
    std::int32_t zero_label = 0;
    auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &zero_label, &top_label);
    auto const result = condition_generated && generated;
    assembler->add_jump_command(exit_label, IntermediateOpCode::label, nullptr, location);
    return result;
}

bool DoWhileStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    if (body == nullptr) {
        *call_count = {};
        return true;
    }
    return body->resolve_body_calls(compiler, is_constructor, next_depth(depth), call_count);
}
}
