#pragma once

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct AdditiveExpressionView : BinaryExpressionView {
    AdditiveExpressionView(SourceLocation const& location, AdditiveOperation operation_value, ExpressionView* left_value, ExpressionView* right_value);

    AdditiveOperation operation = AdditiveOperation::add;

    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    StringAppendResult generate_string_append_code(Compiler* compiler, Assembler* assembler) const override;
};
}
