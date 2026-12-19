#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

namespace engine::lowlevelshader::parser {
struct ASTUnaryMinusExpr : ASTExpr {
    ASTExpr const* operand = nullptr;

    bool evaluate(ConstantEvaluationContext* context, double* result) const override;
};
}
