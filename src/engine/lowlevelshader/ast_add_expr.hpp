#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

namespace engine::lowlevelshader::parser {
struct ASTAddExpr : ASTTwoArgExpr {
    bool evaluate(ConstantEvaluationContext* context, double* result) const override;
};
}
