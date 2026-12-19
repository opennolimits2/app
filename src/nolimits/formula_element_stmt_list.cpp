#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_stmt_list.hpp"

namespace nolimits {
FormulaElementStmtList::~FormulaElementStmtList() = default;

void FormulaElementStmtList::execute(FormulaSymbolTable* table) {
    for (auto* const statement : statements) {
        execute_formula_object(statement, table);
    }
}
}
