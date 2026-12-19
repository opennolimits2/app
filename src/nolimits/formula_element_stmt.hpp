#pragma once

#include "nolimits/formula_element.hpp"

namespace nolimits {
struct FormulaElementStmt : FormulaElementASTObject {
    virtual void execute(FormulaSymbolTable* table) = 0;
};
}
