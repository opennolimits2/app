#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

namespace engine::lowlevelshader::parser {
struct ASTVarExpr : ASTExpr {
    char const* name = nullptr;

    bool evaluate(ConstantEvaluationContext* context, double* result) const override;
};
}
