#include "engine/nlvm/bitwise_expression_view.hpp"

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
BitwiseExpressionView::BitwiseExpressionView(SourceLocation const& location, ExpressionView* left_value, BitwiseOperation operation_value, ExpressionView* right_value)
    : BinaryExpressionView(location, left_value, right_value), operation(operation_value) {
}

bool BitwiseExpressionView::check_rvalue(Compiler* compiler) {
    std::string message = "operator ";
    message.push_back(operation == BitwiseOperation::bitwise_and ? '&' : operation == BitwiseOperation::bitwise_or ? '|' : '^');
    return check_integral_arithmetic(compiler, message);
}
}
