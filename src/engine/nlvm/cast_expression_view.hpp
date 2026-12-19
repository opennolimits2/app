#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct CastExpressionView : ExpressionView {
    CastExpressionView(SourceLocation const& location, ExpressionView* type_value, ExpressionView* operand_value);

    ExpressionView* type = nullptr;
    ExpressionView* operand = nullptr;

    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool refers_to(Compiler const* compiler, Declaration const* variable) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
