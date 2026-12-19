#include "engine/nlvm/expr_stmt.hpp"

#include "engine/nlvm/assignment_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/method_call_expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"
#include "engine/nlvm/postfix_expression_view.hpp"
#include "engine/nlvm/prefix_expression_view.hpp"

#include <cstdint>
#include <optional>

namespace engine::nlvm {
namespace {
bool is_statement_expression(ExpressionView const* expression) {
    return dynamic_cast<AssignmentExpressionView const*>(expression) != nullptr ||
           dynamic_cast<PostfixExpressionView const*>(expression) != nullptr ||
           dynamic_cast<PrefixExpressionView const*>(expression) != nullptr;
}
}

ExprStmt::ExprStmt(SourceLocation const& location, ExpressionView* statement_expression) : Statement(location) {
    expression = statement_expression;
    is_this_call = false;
    is_super_call = false;
}

bool ExprStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    return expression->assigns_definitely(compiler, variable);
}

bool ExprStmt::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    return expression->assigns_possibly(compiler, variable);
}

bool ExprStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (expression == nullptr) {
        compiler->add_error(CompilerMessageCode::not_a_statement, nullptr, location);
        return resolve_passed != 0;
    }
    auto const* const first_call = expression->as_method_call();
    auto* const target = expression;
    if (first_call == nullptr && (target == nullptr || !is_statement_expression(target))) {
        compiler->add_error(CompilerMessageCode::not_a_statement, nullptr, location);
        return resolve_passed != 0;
    }
    resolve_passed = target->check_rvalue(compiler);
    auto const* const call = expression->as_method_call();
    if (call != nullptr) {
        auto const* const method_call = static_cast<MethodCallExpressionView const*>(call);
        is_this_call = method_call->is_this();
        is_super_call = method_call->is_super();
    }
    return resolve_passed != 0;
}

bool ExprStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto const generated = expression->generate_push_value_code(compiler, assembler);
    auto const character = expression->value_type.single_descriptor_character();
    if (character == 'V') {
        return generated;
    }
    auto const location = this->location;
    auto const wide = character == 'D' || character == 'J';
    assembler->append_command(wide ? IntermediateOpCode::pop_wide : IntermediateOpCode::pop, nullptr, location);
    return generated;
}

bool ExprStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    auto resolved = true;
    std::int32_t this_calls = 0;
    if (is_this_call) {
        if (!is_constructor) {
            compiler->add_error(CompilerMessageCode::this_call_outside_constructor, nullptr, location);
            resolved = false;
        } else if (depth != 1) {
            compiler->add_error(CompilerMessageCode::this_call_not_first, nullptr, location);
            resolved = false;
        }
        this_calls = 1;
    }
    call_count->this_calls = this_calls;
    std::int32_t super_calls = 0;
    if (is_super_call) {
        if (!is_constructor) {
            compiler->add_error(CompilerMessageCode::super_call_outside_constructor, nullptr, location);
            resolved = false;
        } else if (depth != 1) {
            compiler->add_error(CompilerMessageCode::super_call_not_first, nullptr, location);
            resolved = false;
        }
        super_calls = 1;
    }
    call_count->super_calls = super_calls;
    return resolved;
}
}
