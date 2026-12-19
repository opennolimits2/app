#include "engine/nlvm/equality_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>

namespace engine::nlvm {
EqualityExpressionView::EqualityExpressionView(SourceLocation const& location, EqualityOperation operation_value, ExpressionView* left_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

bool EqualityExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto* left = this->left;
    auto* right = this->right;
    auto const left_checked = left->check_rvalue(compiler);
    auto const right_checked = right->check_rvalue(compiler);
    if (!(left_checked & right_checked)) {
        return is_value;
    }
    auto const& left_type = left->value_type;
    auto const& right_type = right->value_type;
    if (left_type.is_numeric_type() && right_type.is_numeric_type()) {
        if (!compiler->promote_binary_operands(&location, &this->left, &this->right)) {
            return is_value;
        }
        auto const* promoted_left = this->left;
        auto const* promoted_right = this->right;
        checked = promoted_left->checked ? promoted_right->checked : promoted_left->checked;
        value_type.set_descriptor(compiler->boolean_type_name);
        is_value = true;
        return is_value;
    }
    if (left_type.is_boolean_type() && right_type.is_boolean_type()) {
        checked = left->checked ? right->checked : left->checked;
        value_type.set_descriptor(compiler->boolean_type_name);
        is_value = true;
        return is_value;
    }
    if (left->value_type.is_reference_type() && right->value_type.is_reference_type()) {
        if (!compiler->expand_binary_reference_operands(&location, &this->left, &this->right)) {
            return is_value;
        }
        auto const* expanded_left = this->left;
        auto const* expanded_right = this->right;
        checked = expanded_left->checked ? expanded_right->checked : expanded_left->checked;
        value_type.set_descriptor(compiler->boolean_type_name);
        is_value = true;
        return is_value;
    }
    std::string message = "operator ";
    message.append(operation == EqualityOperation::equal ? "==" : "!=");
    message.append(" is not compatible with ");
    message.append(left->value_type.to_string(true));
    message.push_back(',');
    message.append(right->value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
    return is_value;
}

void EqualityExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    ConstantValue left_value;
    ConstantValue right_value;
    auto const* left = this->left;
    auto const* right = this->right;
    left->compute_constant_value(compiler, &left_value);
    right->compute_constant_value(compiler, &right_value);
    constant->references_field = left_value.references_field || right_value.references_field;
    auto const operation = this->operation;
    auto const operands = left->value_type.type == TypeInfoType::descriptor ? left->equality_operands(right) : EqualityOperands::none;
    switch (operands) {
    case EqualityOperands::boolean:
        if (operation == EqualityOperation::equal) {
            constant->number.integer = (left_value.number.boolean() ^ right_value.number.boolean()) ^ 1;
        } else if (operation == EqualityOperation::not_equal) {
            constant->number.integer = right_value.number.boolean() ^ left_value.number.boolean();
        }
        return;
    case EqualityOperands::integer:
        if (operation == EqualityOperation::not_equal) {
            constant->number.integer = left_value.number.integer != right_value.number.integer;
        } else if (operation == EqualityOperation::equal) {
            constant->number.integer = left_value.number.integer == right_value.number.integer;
        }
        return;
    case EqualityOperands::single: {
        auto const first = left_value.number.single;
        auto const second = right_value.number.single;
        if (std::isnan(first)) {
            if (!std::isnan(second)) {
                constant->number.integer = 0;
            } else if (operation == EqualityOperation::equal || operation == EqualityOperation::not_equal) {
                constant->number.integer = operation == EqualityOperation::not_equal ? 1 : 0;
            }
            return;
        }
        if (std::isnan(second)) {
            constant->number.integer = 0;
            return;
        }
        if (operation == EqualityOperation::not_equal) {
            constant->number.integer = first != second;
        } else if (operation == EqualityOperation::equal) {
            constant->number.integer = first == second;
        }
        return;
    }
    case EqualityOperands::wide: {
        auto const first = left_value.number.wide;
        auto const second = right_value.number.wide;
        if (std::isnan(first)) {
            if (!std::isnan(second)) {
                constant->number.integer = 0;
            } else if (operation == EqualityOperation::equal || operation == EqualityOperation::not_equal) {
                constant->number.integer = operation == EqualityOperation::not_equal ? 1 : 0;
            }
            return;
        }
        if (std::isnan(second)) {
            constant->number.integer = 0;
            return;
        }
        if (operation == EqualityOperation::not_equal) {
            constant->number.integer = first != second;
        } else if (operation == EqualityOperation::equal) {
            constant->number.integer = first == second;
        }
        return;
    }
    case EqualityOperands::long_integer:
        if (operation == EqualityOperation::not_equal) {
            constant->number.integer = left_value.number.long_integer != right_value.number.long_integer;
        } else if (operation == EqualityOperation::equal) {
            constant->number.integer = left_value.number.long_integer == right_value.number.long_integer;
        }
        return;
    case EqualityOperands::reference:
        if (operation == EqualityOperation::not_equal) {
            constant->number.integer = left_value.number.integer != right_value.number.integer;
            if (left_value.number.integer == 2 && left_value.number.integer == right_value.number.integer) {
                constant->number.integer = left_value.text != right_value.text;
            }
        } else if (operation == EqualityOperation::equal) {
            constant->number.integer = left_value.number.integer == right_value.number.integer;
            if (left_value.number.integer == 2 && left_value.number.integer == right_value.number.integer) {
                constant->number.integer = left_value.text == right_value.text;
            }
        }
        return;
    case EqualityOperands::none:
        compiler->add_internal_error("unknown type in nl3d::nlvm::EqualityExpression::computeConstRValue", location);
        return;
    }
}

namespace {
constexpr std::int32_t BOOLEAN_XOR_MASK = 1;
}

bool EqualityExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const location = this->location;
    auto const* left = this->left;
    if (left->value_type.type != TypeInfoType::descriptor) {
        return true;
    }
    auto const* right = this->right;
    auto const operation = this->operation;
    switch (left->equality_operands(right)) {
    case EqualityOperands::boolean: {
        if (!left->checked && !right->checked) {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            bool const result = right_pushed & left_pushed;
            if (operation == EqualityOperation::equal) {
                assembler->add_command(IntermediateOpCode::exclusive_or_int, nullptr, location);
                assembler->add_push_int(BOOLEAN_XOR_MASK, location);
            } else if (operation != EqualityOperation::not_equal) {
                return result;
            }
            assembler->add_command(IntermediateOpCode::exclusive_or_int, nullptr, location);
            return result;
        }
        ConstantValue constant;
        bool result;
        if (!left->checked) {
            result = left->generate_push_value_code(compiler, assembler);
            right->compute_constant_value(compiler, &constant);
        } else {
            result = right->generate_push_value_code(compiler, assembler);
            left->compute_constant_value(compiler, &constant);
        }
        auto const flips = constant.number.boolean() != 0 ? operation == EqualityOperation::not_equal : operation == EqualityOperation::equal;
        if (operation <= EqualityOperation::not_equal && flips) {
            assembler->add_push_int(BOOLEAN_XOR_MASK, location);
            assembler->add_command(IntermediateOpCode::exclusive_or_int, nullptr, location);
        }
        return result;
    }
    case EqualityOperands::integer:
    case EqualityOperands::reference: {
        auto const reference = left->equality_operands(right) == EqualityOperands::reference;
        auto const operands = left->classify_integer_operands(right, compiler);
        bool result;
        if (operands == IntegerOperands::zero_on_left) {
            result = right->generate_push_value_code(compiler, assembler);
        } else if (operands == IntegerOperands::zero_on_right) {
            result = left->generate_push_value_code(compiler, assembler);
        } else {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            result = right_pushed & left_pushed;
        }
        if (operation > EqualityOperation::not_equal) {
            return result;
        }
        auto const labels = assembler->allocate_comparison_labels();
        if (operands != IntegerOperands::both_variable) {
            if (reference) {
                assembler->emit_comparison_value(location, labels, operation == EqualityOperation::equal ? IntermediateOpCode::if_null : IntermediateOpCode::if_non_null);
                return result;
            }
            assembler->emit_comparison_value(location, labels, operation == EqualityOperation::equal ? IntermediateOpCode::if_zero : IntermediateOpCode::if_not_zero);
            return result;
        }
        if (reference) {
            assembler->emit_comparison_value(location, labels,
                                  operation == EqualityOperation::equal ? IntermediateOpCode::if_reference_equal : IntermediateOpCode::if_reference_not_equal);
            return result;
        }
        assembler->emit_comparison_value(location, labels, operation == EqualityOperation::equal ? IntermediateOpCode::if_int_equal : IntermediateOpCode::if_int_not_equal);
        return result;
    }
    case EqualityOperands::single:
    case EqualityOperands::wide:
    case EqualityOperands::long_integer: {
        auto const operands = left->equality_operands(right);
        auto const left_pushed = left->generate_push_value_code(compiler, assembler);
        auto const right_pushed = right->generate_push_value_code(compiler, assembler);
        bool const result = right_pushed & left_pushed;
        auto const compare = operands == EqualityOperands::single   ? IntermediateOpCode::compare_float_less
                             : operands == EqualityOperands::wide ? IntermediateOpCode::compare_double_less
                                                                   : IntermediateOpCode::compare_long;
        if (operation == EqualityOperation::not_equal) {
            assembler->add_command(compare, nullptr, location);
            assembler->add_push_int(BOOLEAN_XOR_MASK, location);
            assembler->add_command(IntermediateOpCode::and_int, nullptr, location);
            return result;
        }
        if (operation != EqualityOperation::equal) {
            return result;
        }
        auto const labels = assembler->allocate_comparison_labels();
        assembler->add_command(compare, nullptr, location);
        assembler->emit_comparison_value(location, labels, IntermediateOpCode::if_zero);
        return result;
    }
    case EqualityOperands::none:
        return true;
    }
    return true;
}

bool EqualityExpressionView::generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                                            std::int32_t const* true_label) const {
    if (!is_value) {
        return false;
    }
    if (generate_constant_jump_code(compiler, assembler, false_label, true_label)) {
        return true;
    }
    auto const* left = this->left;
    auto const* right = this->right;
    auto const location = this->location;
    if (left->value_type.type != TypeInfoType::descriptor) {
        return true;
    }
    auto const operation = this->operation;
    auto const operands = left->equality_operands(right);
    switch (operands) {
    case EqualityOperands::boolean: {
        if (!left->checked && !right->checked) {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            bool const result = right_pushed & left_pushed;
            if (operation > EqualityOperation::not_equal) {
                return result;
            }
            assembler->emit_comparison_jumps(location, false_label, true_label,
                                  {.compare = std::nullopt,
                                   .true_jump = operation == EqualityOperation::equal ? IntermediateOpCode::if_int_equal : IntermediateOpCode::if_int_not_equal,
                                   .false_jump = operation == EqualityOperation::equal ? IntermediateOpCode::if_int_not_equal : IntermediateOpCode::if_int_equal,
                                   .pop = IntermediateOpCode::pop_wide,
                                   .pop_count = 1});
            return result;
        }
        ConstantValue constant;
        bool result;
        if (!left->checked) {
            result = left->generate_push_value_code(compiler, assembler);
            right->compute_constant_value(compiler, &constant);
        } else {
            result = right->generate_push_value_code(compiler, assembler);
            left->compute_constant_value(compiler, &constant);
        }
        if (operation > EqualityOperation::not_equal) {
            return result;
        }
        auto const nonzero_is_true = (constant.number.boolean() != 0) == (operation == EqualityOperation::equal);
        assembler->emit_comparison_jumps(location, false_label, true_label,
                              {.compare = std::nullopt,
                               .true_jump = nonzero_is_true ? IntermediateOpCode::if_not_zero : IntermediateOpCode::if_zero,
                               .false_jump = nonzero_is_true ? IntermediateOpCode::if_zero : IntermediateOpCode::if_not_zero,
                               .pop = IntermediateOpCode::pop,
                               .pop_count = 1});
        return result;
    }
    case EqualityOperands::integer:
    case EqualityOperands::reference: {
        auto const reference = operands == EqualityOperands::reference;
        auto const classified = left->classify_integer_operands(right, compiler);
        bool result;
        if (classified == IntegerOperands::zero_on_left) {
            result = right->generate_push_value_code(compiler, assembler);
        } else if (classified == IntegerOperands::zero_on_right) {
            result = left->generate_push_value_code(compiler, assembler);
        } else {
            auto const left_pushed = left->generate_push_value_code(compiler, assembler);
            auto const right_pushed = right->generate_push_value_code(compiler, assembler);
            result = right_pushed & left_pushed;
        }
        if (operation > EqualityOperation::not_equal) {
            return result;
        }
        auto const equal = operation == EqualityOperation::equal;
        if (classified != IntegerOperands::both_variable) {
            auto const equal_jump = reference ? IntermediateOpCode::if_null : IntermediateOpCode::if_zero;
            auto const not_equal_jump = reference ? IntermediateOpCode::if_non_null : IntermediateOpCode::if_not_zero;
            assembler->emit_comparison_jumps(location, false_label, true_label,
                {.compare = std::nullopt,
                 .true_jump = equal ? equal_jump : not_equal_jump,
                 .false_jump = equal ? not_equal_jump : equal_jump,
                 .pop = IntermediateOpCode::pop,
                 .pop_count = 1});
            return result;
        }
        auto const equal_jump = reference ? IntermediateOpCode::if_reference_equal : IntermediateOpCode::if_int_equal;
        auto const not_equal_jump = reference ? IntermediateOpCode::if_reference_not_equal : IntermediateOpCode::if_int_not_equal;
        assembler->emit_comparison_jumps(location, false_label, true_label,
                              {.compare = std::nullopt,
                               .true_jump = equal ? equal_jump : not_equal_jump,
                               .false_jump = equal ? not_equal_jump : equal_jump,
                               .pop = IntermediateOpCode::pop_wide,
                               .pop_count = 1});
        return result;
    }
    case EqualityOperands::single:
    case EqualityOperands::wide:
    case EqualityOperands::long_integer: {
        auto const left_pushed = left->generate_push_value_code(compiler, assembler);
        auto const right_pushed = right->generate_push_value_code(compiler, assembler);
        bool const result = right_pushed & left_pushed;
        if (operation > EqualityOperation::not_equal) {
            return result;
        }
        auto const compare = operands == EqualityOperands::single   ? IntermediateOpCode::compare_float_less
                             : operands == EqualityOperands::wide ? IntermediateOpCode::compare_double_less
                                                                   : IntermediateOpCode::compare_long;
        assembler->emit_comparison_jumps(location, false_label, true_label,
                              {.compare = compare,
                               .true_jump = operation == EqualityOperation::equal ? IntermediateOpCode::if_zero : IntermediateOpCode::if_not_zero,
                               .false_jump = operation == EqualityOperation::equal ? IntermediateOpCode::if_not_zero : IntermediateOpCode::if_zero,
                               .pop = IntermediateOpCode::pop_wide,
                               .pop_count = operands == EqualityOperands::single ? 1 : 2});
        return result;
    }
    case EqualityOperands::none:
        return true;
    }
    return true;
}
}
