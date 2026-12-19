#include "engine/nlvm/for_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
ForStmt::ForStmt(SourceLocation const& location, Statement* initial_statement, ExpressionView* test, Statement* update_statement,
                            Statement* loop_body) : Statement(location) {
    initializer = initial_statement;
    condition = test;
    update = update_statement;
    body = loop_body;
    if (initial_statement != nullptr) {
        auto const initial_contains_declaration = initial_statement->contains_declaration;
        initial_statement->parent = this;
        contains_declaration = initial_contains_declaration;
    } else {
        contains_declaration = false;
    }
    if (update_statement != nullptr) {
        update_statement->parent = this;
    }
    if (loop_body != nullptr) {
        loop_body->parent = this;
    }
}

bool ForStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (initializer != nullptr && initializer->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (condition == nullptr) {
        return false;
    }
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

bool ForStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    compiler->push_flow_scope();
    if (contains_declaration) {
        compiler->push_local_frame_definition();
    }
    auto initializer_resolved = true;
    if (initializer != nullptr) {
        initializer_resolved = initializer->resolve(compiler);
    }
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) + 1);
    auto condition_resolved = true;
    if (condition != nullptr) {
        condition_resolved = false;
        if (condition->check_rvalue(compiler)) {
            if (condition->value_type.single_descriptor_character() != 'Z') {
                compiler->add_boolean_mismatch_error(condition);
            } else if (!condition->checked) {
                condition_resolved = true;
            } else {
                ConstantValue constant;
                condition->compute_constant_value(compiler, &constant);
                condition_resolved = constant.number.boolean() != 0;
                if (!condition_resolved) {
                    compiler->add_error(CompilerMessageCode::unreachable_statement, nullptr, body->location);
                }
            }
        }
    }
    auto const body_resolved = body->resolve(compiler);
    auto update_resolved = true;
    if (update != nullptr) {
        update_resolved = update->resolve(compiler);
    }
    compiler->loop_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->loop_depth) - 1);
    if (contains_declaration) {
        compiler->pop_local_frame_definition();
    }
    compiler->pop_flow_scope();
    compiler->register_flow_object(this);
    resolve_passed = initializer_resolved && condition_resolved && update_resolved && body_resolved;
    return resolve_passed != 0;
}

bool ForStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const old_count = assembler->label_count;
    std::int32_t exit_label = static_cast<std::int32_t>(static_cast<std::uint32_t>(old_count) + 1);
    std::int32_t top_label = static_cast<std::int32_t>(static_cast<std::uint32_t>(old_count) + 2);
    assembler->label_count = top_label;
    std::int32_t update_label = 0;
    auto const location = this->location;
    if (update != nullptr) {
        assembler->label_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(old_count) + 3);
        update_label = assembler->label_count;
    }
    if (assembler->debug) {
        assembler->append_command(IntermediateOpCode::comment, "// for\n", SourceLocation{});
    }
    std::int32_t zero_label = 0;
    auto generated = true;
    if (initializer != nullptr) {
        generated = initializer->generate_code(compiler, assembler, &exit_label, &zero_label);
    }
    if (condition != nullptr) {
        zero_label = 0;
        auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &exit_label, &zero_label);
        generated = condition_generated && generated;
    }
    assembler->add_jump_command(top_label, IntermediateOpCode::label, nullptr, location);
    auto* const continue_label = update == nullptr ? &top_label : &update_label;
    auto const body_generated = body->generate_code(compiler, assembler, &exit_label, continue_label);
    generated = body_generated && generated;
    if (update != nullptr) {
        assembler->add_jump_command(update_label, IntermediateOpCode::label, nullptr, location);
        zero_label = 0;
        auto const update_generated = update->generate_code(compiler, assembler, &exit_label, &zero_label);
        generated = update_generated && generated;
    }
    if (condition != nullptr) {
        zero_label = 0;
        auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &zero_label, &top_label);
        generated = condition_generated && generated;
    } else {
        assembler->add_jump_command(top_label, IntermediateOpCode::jump, nullptr, location);
    }
    assembler->add_jump_command(exit_label, IntermediateOpCode::label, nullptr, location);
    return generated;
}

bool ForStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    *call_count = {};
    auto const child_depth = next_depth(depth);
    auto resolved = true;
    if (initializer != nullptr) {
        ConstructorCallCount child_calls{};
        resolved = initializer->resolve_body_calls(compiler, is_constructor, child_depth, &child_calls);
        *call_count = call_count->add_calls(child_calls);
    }
    if (update != nullptr) {
        ConstructorCallCount child_calls{};
        auto const child_resolved = update->resolve_body_calls(compiler, is_constructor, child_depth, &child_calls);
        resolved = child_resolved && resolved;
        *call_count = call_count->add_calls(child_calls);
    }
    if (body != nullptr) {
        ConstructorCallCount child_calls{};
        auto const child_resolved = body->resolve_body_calls(compiler, is_constructor, child_depth, &child_calls);
        resolved = child_resolved && resolved;
        *call_count = call_count->add_calls(child_calls);
    }
    return resolved;
}
}
