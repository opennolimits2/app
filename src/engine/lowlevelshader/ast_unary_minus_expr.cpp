#include "engine/lowlevelshader/ast_unary_minus_expr.hpp"

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

namespace engine::lowlevelshader::parser {
bool ASTUnaryMinusExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    if (operand == nullptr) {
        context->report_evaluation_error(&location, "Internal error: expr is null");
        return false;
    }
    double value;
    if (!operand->evaluate(context, &value)) {
        return false;
    }
    *result = -value;
    return true;
}
}
