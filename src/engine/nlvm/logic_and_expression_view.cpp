#include "engine/nlvm/logic_and_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
void LogicAndExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    left->compute_constant_value(compiler, constant);
    if (constant->number.boolean() == 0) {
        return;
    }
    auto const references_field = constant->references_field;
    right->compute_constant_value(compiler, constant);
    constant->references_field = constant->references_field || references_field;
}

bool LogicAndExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    return generate_logic_push_value_code(left, right, compiler, assembler, IntermediateOpCode::if_zero);
}

bool LogicAndExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                            std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    if (generate_constant_jump_code(compiler, assembler, false_label, true_label)) {
        return true;
    }
    auto const* left = this->left;
    auto const* right = this->right;
    if (*false_label != 0) {
        std::int32_t const no_label = 0;
        auto const left_generated = left->generate_conditional_jump_code(compiler, assembler, false_label, &no_label);
        auto const right_generated = right->generate_conditional_jump_code(compiler, assembler, false_label, true_label);
        return right_generated & left_generated;
    }
    auto const label = assembler->next_label();
    std::int32_t const no_left_label = 0;
    auto const left_generated = left->generate_conditional_jump_code(compiler, assembler, &label, &no_left_label);
    std::int32_t const no_right_label = 0;
    auto const right_generated = right->generate_conditional_jump_code(compiler, assembler, &no_right_label, true_label);
    auto const result = right_generated & left_generated;
    assembler->add_jump_command(label, IntermediateOpCode::label, nullptr, location);
    return result;
}

bool LogicAndExpressionView::assigns_definitely(Compiler const* compiler, Declaration const* variable) const {
    auto const* left = this->left;
    if (left->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (!is_value || !left->checked) {
        return false;
    }
    ConstantValue value;
    left->compute_constant_value(const_cast<Compiler*>(compiler), &value);
    if (value.number.boolean() == 0) {
        return false;
    }
    return right->assigns_definitely(compiler, variable);
}

bool LogicAndExpressionView::check_rvalue(Compiler* compiler) {
    return check_logic_operands(compiler, false, "operator && cannot be applied to ");
}
}
