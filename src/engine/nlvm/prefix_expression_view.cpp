#include "engine/nlvm/prefix_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"

namespace engine::nlvm {
PrefixExpressionView::PrefixExpressionView(SourceLocation const& location, IncrementOperation operation_value, ExpressionView* operand_value)
    : ExpressionView(location), operand(operand_value), operation(operation_value) {
}

bool PrefixExpressionView::requires_this() const {
    return operand->requires_this();
}

bool PrefixExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    auto const* target = operand;
    auto const prepared = target->generate_pre_store_code(compiler, assembler, false);
    auto const pushed = operand->generate_push_value_code(compiler, assembler);
    auto const location = this->location;
    assembler->generate_increment_step(target, operation, location);
    auto const stored = operand->generate_store_code(compiler, assembler, true);
    return stored & pushed & prepared;
}

bool PrefixExpressionView::check_rvalue(Compiler* compiler) {
    return check_increment_operand(operand, operation, compiler);
}
}
