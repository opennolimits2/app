#include "engine/lowlevelshader/ast_local_const_expr_decl_stmt.hpp"

namespace engine::lowlevelshader::parser {
void ASTLocalConstExprDeclStmt::execute(ParserTools* tools) const {
    if (expression == nullptr) {
        tools->record_error(location, "Internal error: expr is nullptr");
        return;
    }
    double value = 0;
    if (expression->evaluate(tools, &value)) {
        tools->declare_local_const(location, name, value);
    }
}
}
