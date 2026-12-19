#include "engine/lowlevelshader/ast_var_expr.hpp"

#include "engine/lowlevelshader/low_level_shader_nodes.hpp"

namespace engine::lowlevelshader::parser {
bool ASTVarExpr::evaluate(ConstantEvaluationContext* context, double* result) const {
    return static_cast<ParserTools const*>(context)->evaluate_constant(location, name, result);
}
}
