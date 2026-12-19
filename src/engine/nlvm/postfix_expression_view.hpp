#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct PostfixExpressionView : ExpressionView {
    PostfixExpressionView(SourceLocation const& location, ExpressionView* operand_value, IncrementOperation operation_value);

    ExpressionView* operand = nullptr;
    IncrementOperation operation = IncrementOperation::increment;

    bool check_rvalue(Compiler* compiler) override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
