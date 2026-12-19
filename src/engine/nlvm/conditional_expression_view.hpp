#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct ConditionalExpressionView : ExpressionView {
    ConditionalExpressionView(SourceLocation const& location, ExpressionView* condition_value, ExpressionView* when_true_value,
                              ExpressionView* when_false_value);

    ExpressionView* condition = nullptr;
    ExpressionView* when_true = nullptr;
    ExpressionView* when_false = nullptr;

    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const override;
    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
