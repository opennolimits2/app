#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ReferenceCastExpressionView : ExpressionView {
    ReferenceCastExpressionView(SourceLocation const& location, ExpressionView* cast_operand, TypeInfo const& type, bool is_explicit_cast);
    ~ReferenceCastExpressionView() override;

    ExpressionView* operand = nullptr;
    TypeInfo target_type;
    bool is_explicit_cast = false;
    bool cast_state = false;

    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
