#pragma once

#include "engine/nlvm/binary_expression_view.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_operations.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct AssignmentExpressionView : BinaryExpressionView {
    AssignmentExpressionView(SourceLocation const& location, AssignmentOperation operation_value, ExpressionView* target_value, ExpressionView* value_value);

    AssignmentOperation operation = AssignmentOperation::assign;

    bool check_rvalue(Compiler* compiler) override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const override;
};
}
