#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_case_list.hpp"
#include "nolimits/formula_element_stmt.hpp"

namespace nolimits {
struct FormulaElementSwitchStmt : FormulaElementStmt {
    FormulaElementASTObject* selector;
    FormulaElementCaseList* cases;
    FormulaElementASTObject* default_body;

    void execute(FormulaSymbolTable* table) override;
};
}
