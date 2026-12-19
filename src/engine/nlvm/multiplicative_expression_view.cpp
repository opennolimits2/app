#include "engine/nlvm/multiplicative_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::nlvm {
MultiplicativeExpressionView::MultiplicativeExpressionView(SourceLocation const& location, MultiplicativeOperation operation_value, ExpressionView* left_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

namespace {
char const* const unknown_type_text = "unknown type in nl3d::nlvm::MultiplicativeExpression::computeConstRValue";
}

bool MultiplicativeExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto const left_ok = left->check_rvalue(compiler);
    auto const right_ok = right->check_rvalue(compiler);
    if (!(left_ok && right_ok)) {
        return is_value;
    }
    if (left->value_type.is_arithmetic_type() && right->value_type.is_arithmetic_type()) {
        if (!compiler->promote_binary_operands(&location, &left, &right)) {
            return is_value;
        }
        auto* const left = this->left;
        auto* const right = this->right;
        if (left->checked && right->checked) {
            if (operation == MultiplicativeOperation::multiply) {
                checked = true;
            } else if (right->value_type.has_descriptor_character('I')) {
                ConstantValue right_value;
                right->compute_constant_value(compiler, &right_value);
                checked = right_value.number.integer != 0;
            } else if (right->value_type.has_descriptor_character('J')) {
                ConstantValue right_value;
                right->compute_constant_value(compiler, &right_value);
                checked = right_value.number.long_integer != 0;
            } else {
                checked = true;
            }
        }
        value_type.assign(left->value_type);
        is_value = true;
        return is_value;
    }
    std::string text("operator ");
    if (operation <= MultiplicativeOperation::modulo) {
        text.push_back("*/%"[static_cast<std::size_t>(operation)]);
    }
    text.append(" cannot be applied to ");
    text.append(left->value_type.to_string(true));
    text.push_back(',');
    text.append(right->value_type.to_string(true));
    compiler->add_error(CompilerMessageCode::incompatible_types, text.c_str(), location);
    return is_value;
}

void MultiplicativeExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    ConstantValue left_value;
    ConstantValue right_value;
    left->compute_constant_value(compiler, &left_value);
    right->compute_constant_value(compiler, &right_value);
    constant->references_field = left_value.references_field || right_value.references_field;
    auto const operation = this->operation;
    auto const& location = this->location;
    auto const& left_type = left->value_type;
    if (left_type.has_descriptor_character('D')) {
        if (operation == MultiplicativeOperation::multiply) {
            constant->number.wide = left_value.number.wide * right_value.number.wide;
        } else if (operation == MultiplicativeOperation::divide) {
            constant->number.wide = left_value.number.wide / right_value.number.wide;
        } else if (operation == MultiplicativeOperation::modulo) {
            constant->number.wide = std::fmod(left_value.number.wide, right_value.number.wide);
        }
        return;
    }
    if (left_type.has_descriptor_character('F')) {
        if (operation == MultiplicativeOperation::multiply) {
            constant->number.single = left_value.number.single * right_value.number.single;
        } else if (operation == MultiplicativeOperation::divide) {
            constant->number.single = left_value.number.single / right_value.number.single;
        } else if (operation == MultiplicativeOperation::modulo) {
            constant->number.single = std::fmod(left_value.number.single, right_value.number.single);
        }
        return;
    }
    if (left_type.has_descriptor_character('I')) {
        if (operation == MultiplicativeOperation::multiply) {
            constant->number.integer = static_cast<std::int32_t>(static_cast<std::uint32_t>(right_value.number.integer) *
                                                                  static_cast<std::uint32_t>(left_value.number.integer));
        } else if (operation == MultiplicativeOperation::divide || operation == MultiplicativeOperation::modulo) {
            if (right_value.number.integer == 0) {
                compiler->add_error(CompilerMessageCode::division_by_zero_in_constant, nullptr, location);
            } else if (operation == MultiplicativeOperation::divide) {
                constant->number.integer = divided(left_value.number.integer, right_value.number.integer);
            } else {
                constant->number.integer = division_remainder(left_value.number.integer, right_value.number.integer);
            }
        }
        return;
    }
    if (left_type.has_descriptor_character('J')) {
        if (operation == MultiplicativeOperation::multiply) {
            constant->number.long_integer = static_cast<std::int64_t>(static_cast<std::uint64_t>(right_value.number.long_integer) *
                                                                       static_cast<std::uint64_t>(left_value.number.long_integer));
        } else if (operation == MultiplicativeOperation::divide || operation == MultiplicativeOperation::modulo) {
            if (right_value.number.long_integer == 0) {
                compiler->add_error(CompilerMessageCode::division_by_zero_in_constant, nullptr, location);
            } else if (operation == MultiplicativeOperation::divide) {
                constant->number.long_integer = divided(left_value.number.long_integer, right_value.number.long_integer);
            } else {
                constant->number.long_integer = division_remainder(left_value.number.long_integer, right_value.number.long_integer);
            }
        }
        return;
    }
    compiler->add_internal_error(unknown_type_text, location);
}
}
