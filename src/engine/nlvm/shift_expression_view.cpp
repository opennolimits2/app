#include "engine/nlvm/shift_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
ShiftExpressionView::ShiftExpressionView(SourceLocation const& location, ExpressionView* left_value, ShiftOperation operation_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

bool ShiftExpressionView::check_rvalue(Compiler* compiler) {
    std::string message = "operator ";
    message.append(operation == ShiftOperation::shift_left ? "<<" : operation == ShiftOperation::shift_right ? ">>" : ">>>");
    return check_integral_arithmetic(compiler, message);
}
}
