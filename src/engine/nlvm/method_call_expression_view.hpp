#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct ExpressionListView;

struct MethodCallExpressionView : ExpressionView {
    MethodCallExpressionView(SourceLocation const& location, ExpressionView* target_value, ExpressionListView const* arguments_value);

    ExpressionView* target = nullptr;
    ExpressionListView const* arguments = nullptr;

    ExpressionView const* as_method_call() const override;
    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool is_this() const override;
    bool is_super() const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
