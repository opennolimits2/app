#include "engine/lowlevelshader/ast_global_const_expr_decl.hpp"

namespace engine::lowlevelshader::parser {
void ASTGlobalConstExprDecl::execute(ParserTools* tools) const {
    if (expression == nullptr) {
        tools->record_error(location, "Internal error: expr is nullptr");
        return;
    }
    double value = 0;
    if (expression->evaluate(tools, &value)) {
        tools->declare_global_const(location, name, value);
    }
}
}
