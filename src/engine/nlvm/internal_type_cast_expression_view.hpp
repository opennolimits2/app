#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct InternalTypeCastExpressionView : ExpressionView {
    InternalTypeCastExpressionView(SourceLocation const& location, ExpressionView* cast_operand, NumericConversion cast_conversion);

    ExpressionView* operand = nullptr;
    NumericConversion numeric_conversion = NumericConversion::byte_to_int;

    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
