#include "engine/nlvm/if_else_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
IfElseStmt::IfElseStmt(SourceLocation const& location, ExpressionView* test, Statement* then_branch, Statement* else_branch) : Statement(location) {
    then_statement = then_branch;
    else_statement = else_branch;
    condition = test;
    if (then_branch != nullptr) {
        then_branch->parent = this;
    }
    if (else_branch != nullptr) {
        else_branch->parent = this;
    }
}

bool IfElseStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (condition->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (condition->checked) {
        ConstantValue constant;
        condition->compute_constant_value(const_cast<Compiler*>(compiler), &constant);
        if (constant.number.boolean() != 0) {
            return then_statement->assigns_definitely(compiler, variable);
        }
        if (else_statement != nullptr) {
            return else_statement->assigns_definitely(compiler, variable);
        }
    }
    if (else_statement == nullptr) {
        return false;
    }
    if (!then_statement->assigns_definitely(compiler, variable)) {
        return false;
    }
    return else_statement->assigns_definitely(compiler, variable);
}

bool IfElseStmt::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    if (condition->assigns_possibly(compiler, variable)) {
        return true;
    }
    if (then_statement->assigns_possibly(compiler, variable)) {
        return true;
    }
    if (else_statement == nullptr) {
        return false;
    }
    return else_statement->assigns_possibly(compiler, variable);
}

bool IfElseStmt::breaks_before_assignment(Compiler const* compiler, DeclarationView const* variable) const {
    if (then_statement->breaks_before_assignment(compiler, variable)) {
        return true;
    }
    if (else_statement == nullptr) {
        return false;
    }
    return else_statement->breaks_before_assignment(compiler, variable);
}

bool IfElseStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    compiler->push_flow_scope();
    compiler->push_registered_flow_scope();
    auto const condition_resolved = condition->check_rvalue(compiler);
    compiler->push_flow_scope();
    compiler->push_registered_flow_scope();
    auto const then_resolved = then_statement->resolve(compiler);
    compiler->pop_flow_scope();
    compiler->pop_registered_flow_scope();
    auto else_resolved = true;
    auto else_completes = false;
    auto else_breaks = false;
    if (else_statement != nullptr) {
        compiler->push_flow_scope();
        compiler->push_registered_flow_scope();
        else_resolved = else_statement->resolve(compiler);
        compiler->pop_flow_scope();
        compiler->pop_registered_flow_scope();
        else_completes = else_statement->completes_abruptly;
        else_breaks = else_statement->contains_break;
    }
    auto failed = true;
    if (condition_resolved) {
        if (condition->value_type.single_descriptor_character() != 'Z') {
            compiler->add_boolean_mismatch_error(condition);
        } else if (!condition->checked) {
            completes_abruptly = else_completes && then_statement->completes_abruptly;
            contains_break = else_breaks && then_statement->contains_break;
            failed = false;
        } else {
            ConstantValue constant;
            condition->compute_constant_value(compiler, &constant);
            if (constant.number.boolean() != 0) {
                if (then_statement->completes_abruptly) {
                    completes_abruptly = true;
                }
                if (then_statement->contains_break) {
                    contains_break = true;
                }
            } else {
                if (else_completes) {
                    completes_abruptly = true;
                }
                if (else_breaks) {
                    contains_break = true;
                }
            }
            failed = false;
        }
    }
    compiler->pop_flow_scope();
    compiler->pop_registered_flow_scope();
    if (!(failed || !then_resolved) && else_resolved) {
        resolve_passed = 1;
        compiler->register_flow_object(this);
    }
    return resolve_passed != 0;
}

bool IfElseStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const location = this->location;
    if (condition->checked) {
        ConstantValue constant;
        condition->compute_constant_value(compiler, &constant);
        auto const value = constant.number.boolean();
        if (else_statement == nullptr && value == 0) {
            return true;
        }
        if (value != 0) {
            return then_statement->generate_code(compiler, assembler, first_label, second_label);
        }
        return else_statement->generate_code(compiler, assembler, first_label, second_label);
    }
    if (else_statement == nullptr) {
        std::int32_t end_label = assembler->next_label();
        std::int32_t true_label = 0;
        auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &end_label, &true_label);
        auto const then_generated = then_statement->generate_code(compiler, assembler, first_label, second_label);
        auto const generated = then_generated && condition_generated;
        assembler->add_jump_command(end_label, IntermediateOpCode::label, nullptr, location);
        return generated;
    }
    std::int32_t end_label = 0;
    std::int32_t else_label = assembler->next_label();
    std::int32_t true_label = 0;
    auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &else_label, &true_label);
    auto const then_completes = then_statement->completes_abruptly;
    auto const then_generated = then_statement->generate_code(compiler, assembler, first_label, second_label);
    auto generated = then_generated && condition_generated;
    if (!then_completes) {
        end_label = assembler->next_label();
        assembler->add_jump_command(end_label, IntermediateOpCode::jump, nullptr, location);
    }
    assembler->add_jump_command(else_label, IntermediateOpCode::label, nullptr, location);
    auto const else_generated = else_statement->generate_code(compiler, assembler, first_label, second_label);
    generated = generated && else_generated;
    if (then_completes != 0) {
        return generated;
    }
    assembler->add_jump_command(end_label, IntermediateOpCode::label, nullptr, location);
    return generated;
}

bool IfElseStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    auto const child_depth = next_depth(depth);
    auto resolved = then_statement->resolve_body_calls(compiler, is_constructor, child_depth, call_count);
    if (else_statement == nullptr) {
        return resolved;
    }
    ConstructorCallCount else_calls{};
    auto const else_resolved = else_statement->resolve_body_calls(compiler, is_constructor, child_depth, &else_calls);
    resolved = else_resolved && resolved;
    *call_count = call_count->add_calls(else_calls);
    return resolved;
}
}
