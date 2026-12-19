#include "engine/nlvm/while_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
WhileStmt::WhileStmt(SourceLocation const& location, ExpressionView* test, Statement* loop_body) : Statement(location) {
    condition = test;
    body = loop_body;
    if (loop_body != nullptr) {
        loop_body->parent = this;
    }
}

bool WhileStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (condition->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (resolve_passed == 0 || !condition->checked) {
        return false;
    }
    ConstantValue constant;
    condition->compute_constant_value(const_cast<Compiler*>(compiler), &constant);
    if (constant.number.boolean() == 0) {
        return false;
    }
    return body->assigns_definitely(compiler, variable);
}

bool WhileStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    compiler->push_flow_scope();
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) + 1);
    if (condition->check_rvalue(compiler)) {
        if (condition->value_type.single_descriptor_character() != 'Z') {
            compiler->add_boolean_mismatch_error(condition);
        } else if (!condition->checked) {
            resolve_passed = body->resolve(compiler);
        } else {
            ConstantValue constant;
            condition->compute_constant_value(compiler, &constant);
            if (constant.number.boolean() == 0) {
                compiler->add_error(CompilerMessageCode::unreachable_statement, nullptr, body->location);
            } else {
                resolve_passed = body->resolve(compiler);
            }
        }
    }
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) - 1);
    compiler->pop_flow_scope();
    compiler->register_flow_object(this);
    return resolve_passed != 0;
}

bool WhileStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const location = this->location;
    auto const first = static_cast<std::int32_t>(static_cast<std::uint32_t>(assembler->label_count) + 1);
    std::int32_t top_label = first;
    std::int32_t exit_label = static_cast<std::int32_t>(static_cast<std::uint32_t>(assembler->label_count) + 2);
    assembler->label_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(assembler->label_count) + 3);
    std::int32_t body_label = assembler->label_count;
    assembler->add_jump_command(top_label, IntermediateOpCode::label, nullptr, location);
    std::int32_t zero_label = 0;
    auto generated = condition->generate_conditional_jump_code(compiler, assembler, &exit_label, &zero_label);
    assembler->add_jump_command(body_label, IntermediateOpCode::label, nullptr, location);
    if (body != nullptr) {
        auto const body_generated = body->generate_code(compiler, assembler, &exit_label, &top_label);
        generated = body_generated && generated;
    }
    zero_label = 0;
    auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &zero_label, &body_label);
    auto const result = condition_generated && generated;
    assembler->add_jump_command(exit_label, IntermediateOpCode::label, nullptr, location);
    return result;
}

bool WhileStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    if (body == nullptr) {
        *call_count = {};
        return true;
    }
    return body->resolve_body_calls(compiler, is_constructor, next_depth(depth), call_count);
}
}
