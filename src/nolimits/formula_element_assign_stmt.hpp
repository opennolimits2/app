#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_stmt.hpp"

#include <cstdint>

namespace nolimits {
struct FormulaElementAssignStmt : FormulaElementStmt {
    std::int32_t variable_index;
    FormulaElementASTObject* expression;

    void execute(FormulaSymbolTable* table) override;
};
}
