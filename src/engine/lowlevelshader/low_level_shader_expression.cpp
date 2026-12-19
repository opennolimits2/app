#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include "engine/lowlevelshader/ast_add_expr.hpp"
#include "engine/lowlevelshader/ast_div_expr.hpp"
#include "engine/lowlevelshader/ast_mul_expr.hpp"
#include "engine/lowlevelshader/ast_sub_expr.hpp"

namespace engine::lowlevelshader::parser {

namespace {

struct Operands {
    bool evaluated = false;
    double left = 0;
    double right = 0;
};

Operands evaluate_operands(ASTTwoArgExpr const& expression, ConstantEvaluationContext* context) {
    Operands operands;
    if (!expression.left->evaluate(context, &operands.left)) {
        return operands;
    }
    if (!expression.right->evaluate(context, &operands.right)) {
        return operands;
    }
    operands.evaluated = true;
    return operands;
}

bool has_operands(ASTTwoArgExpr const& expression, ConstantEvaluationContext* context) {
    if (expression.left != nullptr && expression.right != nullptr) {
        return true;
    }
    context->report_evaluation_error(&expression.location, "Internal error: expr is null");
    return false;
}
}

bool ASTAddExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    if (!has_operands(*this, context)) {
        return false;
    }
    auto operands = evaluate_operands(*this, context);
    if (!operands.evaluated) {
        return false;
    }
    *result = operands.left + operands.right;
    return true;
}

bool ASTSubExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    if (!has_operands(*this, context)) {
        return false;
    }
    auto operands = evaluate_operands(*this, context);
    if (!operands.evaluated) {
        return false;
    }
    *result = operands.left - operands.right;
    return true;
}

bool ASTMulExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    if (!has_operands(*this, context)) {
        return false;
    }
    auto operands = evaluate_operands(*this, context);
    if (!operands.evaluated) {
        return false;
    }
    *result = operands.left * operands.right;
    return true;
}

bool ASTDivExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    if (!has_operands(*this, context)) {
        return false;
    }
    auto operands = evaluate_operands(*this, context);
    if (!operands.evaluated) {
        return false;
    }
    if (operands.right == 0) {
        context->report_evaluation_error(&location, "division by zero");
        return false;
    }
    *result = operands.left / operands.right;
    return true;
}
}
