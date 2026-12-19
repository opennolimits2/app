#include "engine/nlvm/postfix_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"

namespace engine::nlvm {
PostfixExpressionView::PostfixExpressionView(SourceLocation const& location, ExpressionView* operand_value, IncrementOperation operation_value)
    : ExpressionView(location), operand(operand_value), operation(operation_value) {
}

bool PostfixExpressionView::requires_this() const {
    return operand->requires_this();
}

bool PostfixExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const* target = operand;
    auto const pushed = target->generate_push_value_code(compiler, assembler);
    auto const prepared = operand->generate_pre_store_code(compiler, assembler, true);
    auto const location = this->location;
    assembler->generate_increment_step(target, operation, location);
    auto const stored = operand->generate_store_code(compiler, assembler, false);
    return stored & prepared & pushed;
}

bool PostfixExpressionView::check_rvalue(Compiler* compiler) {
    return check_increment_operand(operand, operation, compiler);
}
}
