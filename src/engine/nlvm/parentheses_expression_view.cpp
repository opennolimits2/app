#include "engine/nlvm/parentheses_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
ParenthesesExpressionView::ParenthesesExpressionView(SourceLocation const& location, ExpressionView* inner_value)
    : ExpressionView(location), inner(inner_value) {
}

void ParenthesesExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    inner->compute_constant_value(compiler, constant);
}

bool ParenthesesExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    return inner->generate_push_value_code(compiler, assembler);
}

bool ParenthesesExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                               std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    if (generate_constant_jump_code(compiler, assembler, false_label, true_label)) {
        return true;
    }
    return inner->generate_conditional_jump_code(compiler, assembler, false_label, true_label);
}

bool ParenthesesExpressionView::generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    return inner->generate_pre_store_code(compiler, assembler, keep_value);
}

bool ParenthesesExpressionView::generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    return inner->generate_store_code(compiler, assembler, keep_value);
}

bool ParenthesesExpressionView::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    return inner->assigns_definitely(compiler, variable);
}

bool ParenthesesExpressionView::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    return inner->assigns_possibly(compiler, variable);
}

bool ParenthesesExpressionView::refers_to(Compiler const* compiler, DeclarationView const* variable) const {
    if (!is_variable) {
        return false;
    }
    return inner->refers_to(compiler, variable);
}

bool ParenthesesExpressionView::requires_this() const {
    return inner->requires_this();
}

bool ParenthesesExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (inner->check_rvalue(compiler)) {
        checked = inner->checked;
        is_value = true;
        value_type.assign(inner->value_type);
    }
    return is_value;
}

bool ParenthesesExpressionView::check_lvalue(Compiler* compiler) {
    if (is_variable) {
        return true;
    }
    if (inner->check_lvalue(compiler)) {
        is_variable = true;
        value_type.assign(inner->value_type);
    }
    return is_variable;
}
}
