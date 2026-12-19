#include "engine/nlvm/binary_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
BinaryExpressionView::BinaryExpressionView(SourceLocation const& location, ExpressionView* left_value, ExpressionView* right_value)
    : ExpressionView(location), left(left_value), right(right_value) {
}

bool BinaryExpressionView::assigns_definitely(Compiler const* compiler, Declaration const* variable) const {
    if (left->assigns_definitely(compiler, variable)) {
        return true;
    }
    return right->assigns_definitely(compiler, variable);
}

bool BinaryExpressionView::assigns_possibly(Compiler const* compiler, Declaration const* variable) const {
    if (left->assigns_possibly(compiler, variable)) {
        return true;
    }
    return right->assigns_possibly(compiler, variable);
}

bool BinaryExpressionView::requires_this() const {
    if (left->requires_this()) {
        return true;
    }
    return right->requires_this();
}

bool BinaryExpressionView::check_integral_arithmetic(Compiler* compiler, std::string& message) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto const left_checked = left->check_rvalue(compiler);
    auto const right_checked = right->check_rvalue(compiler);
    if (!(left_checked & right_checked)) {
        return is_value;
    }
    if (!left->value_type.is_integral_or_long_type() || !right->value_type.is_integral_or_long_type()) {
        message.append(" cannot be applied to ");
        message.append(left->value_type.to_string(true));
        message.push_back(',');
        message.append(right->value_type.to_string(true));
        compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
        return is_value;
    }
    if (!compiler->promote_binary_operands(&location, &left, &right)) {
        return is_value;
    }
    checked = left->checked ? right->checked : left->checked;
    value_type.assign(left->value_type);
    is_value = true;
    return is_value;
}

bool BinaryExpressionView::check_logic_operands(Compiler* compiler, bool scoping_constant, char const* message_prefix) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto const left_checked = left->check_rvalue(compiler);
    is_value = left_checked;
    auto flow_scope_pushed = true;
    if (left_checked && left->value_type.is_boolean_type() && left->checked) {
        ConstantValue constant;
        left->compute_constant_value(compiler, &constant);
        flow_scope_pushed = (constant.number.boolean() != 0) == scoping_constant;
    }
    if (flow_scope_pushed) {
        compiler->push_flow_scope();
    }
    if (right->check_rvalue(compiler)) {
        is_value = is_value;
    } else {
        is_value = false;
    }
    if (flow_scope_pushed) {
        compiler->pop_flow_scope();
    }
    if (!is_value) {
        return false;
    }
    if (!left->value_type.is_boolean_type() || !right->value_type.is_boolean_type()) {
        std::string message(message_prefix);
        message.append(left->value_type.to_string(true));
        message.push_back(',');
        message.append(right->value_type.to_string(true));
        compiler->add_error(CompilerMessageCode::incompatible_types, message.c_str(), location);
        is_value = false;
        return false;
    }
    if (left->checked) {
        ConstantValue constant;
        left->compute_constant_value(compiler, &constant);
        if ((constant.number.boolean() != 0) == scoping_constant || right->checked) {
            checked = true;
        }
    }
    value_type.set_descriptor(compiler->boolean_type_name);
    return is_value;
}
}
