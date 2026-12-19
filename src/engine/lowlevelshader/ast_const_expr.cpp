#include "engine/lowlevelshader/ast_const_expr.hpp"

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

namespace engine::lowlevelshader::parser {
bool ASTConstExpr::evaluate(ConstantEvaluationContext*, double* result) const {
    *result = value;
    return true;
}
}
