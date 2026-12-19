#include "engine/nlvm/conditional_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::nlvm {
ConditionalExpressionView::ConditionalExpressionView(SourceLocation const& location, ExpressionView* condition_value, ExpressionView* when_true_value,
                                                     ExpressionView* when_false_value)
    : ExpressionView(location), condition(condition_value), when_true(when_true_value), when_false(when_false_value) {
}

bool ConditionalExpressionView::assigns_possibly(Compiler const* compiler, DeclarationView const* variable) const {
    if (condition->assigns_possibly(compiler, variable) || when_true->assigns_possibly(compiler, variable)) {
        return true;
    }
    return when_false->assigns_possibly(compiler, variable);
}

bool ConditionalExpressionView::requires_this() const {
    if (condition->requires_this() || when_true->requires_this()) {
        return true;
    }
    return when_false->requires_this();
}

bool ConditionalExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const first_label = assembler->label_count;
    auto const end_label = first_label + 1;
    assembler->label_count = first_label + 2;
    auto const else_label = first_label + 2;
    auto const location = this->location;
    std::int32_t const no_label = 0;
    auto const condition_generated = condition->generate_conditional_jump_code(compiler, assembler, &else_label, &no_label);
    auto const true_generated = when_true->generate_push_value_code(compiler, assembler);
    assembler->add_jump_command(end_label, IntermediateOpCode::jump, nullptr, location);
    assembler->add_jump_command(else_label, IntermediateOpCode::label, nullptr, location);
    auto const false_generated = when_false->generate_push_value_code(compiler, assembler);
    auto const result = false_generated & true_generated & condition_generated;
    assembler->add_jump_command(end_label, IntermediateOpCode::label, nullptr, location);
    return result;
}

bool ConditionalExpressionView::assigns_definitely(Compiler const* compiler, Declaration const* variable) const {
    if (condition->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (!is_value || !condition->checked) {
        return false;
    }
    ConstantValue value;
    condition->compute_constant_value(const_cast<Compiler*>(compiler), &value);
    auto const* branch = value.number.boolean() != 0 ? when_true : when_false;
    return branch->assigns_definitely(compiler, variable);
}

void ConditionalExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    ConstantValue true_value;
    ConstantValue false_value;
    condition->compute_constant_value(compiler, constant);
    when_true->compute_constant_value(compiler, &true_value);
    when_false->compute_constant_value(compiler, &false_value);
    auto const& chosen = constant->number.boolean() != 0 ? true_value : false_value;
    constant->number = chosen.number;
    constant->text = chosen.text;
    constant->references_field = true_value.references_field || false_value.references_field;
}

bool ConditionalExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto const condition_checked = condition->check_rvalue(compiler);
    auto const true_checked = when_true->check_rvalue(compiler);
    auto const false_checked = when_false->check_rvalue(compiler);
    auto condition_failed = true;
    if (condition_checked) {
        if (condition->value_type.is_boolean_type()) {
            condition_failed = false;
        } else {
            TypeInfo boolean_type;
            boolean_type.set_descriptor(compiler->boolean_type_name);
            compiler->add_type_mismatch_error(boolean_type, condition->value_type, location);
        }
    }
    if (true_checked & false_checked) {
        auto const* const true_type = &when_true->value_type;
        auto const* const false_type = &when_false->value_type;
        TypeInfo const* assigned_type = nullptr;
        if (when_true->value_type.type == TypeInfoType::descriptor && !when_true->value_type.has_descriptor_character('V') && true_type->equals(*false_type)) {
            assigned_type = true_type;
        } else if (when_true->value_type.is_numeric_type() && when_false->value_type.is_numeric_type()) {
            if (!compiler->promote_binary_operands(&location, &when_true, &when_false)) {
                return is_value;
            }
            value_type.assign(when_true->value_type);
        } else if (true_type->is_reference_type() && false_type->is_null_type()) {
            assigned_type = true_type;
        } else if (true_type->is_null_type() && false_type->is_reference_type()) {
            assigned_type = false_type;
        } else {
            compiler->add_type_mismatch_error(*true_type, *false_type, location);
            return is_value;
        }
        if (assigned_type != nullptr) {
            value_type.assign(*assigned_type);
        }
    }
    if (condition_failed || !true_checked || !false_checked) {
        return is_value;
    }
    checked = condition->checked && when_true->checked && when_false->checked;
    is_value = true;
    return is_value;
}
}
