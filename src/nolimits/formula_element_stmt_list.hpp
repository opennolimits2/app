#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_stmt.hpp"

#include <vector>

namespace nolimits {
struct FormulaElementStmtList : FormulaElementStmt {
    std::vector<FormulaElementASTObject*> statements;

    ~FormulaElementStmtList() override;
    void execute(FormulaSymbolTable* table) override;
};
}
