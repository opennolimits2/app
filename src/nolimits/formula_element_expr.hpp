#pragma once

#include "nolimits/formula_element.hpp"

namespace nolimits {
struct FormulaElementExpr : FormulaElementASTObject {
    virtual double evaluate(FormulaSymbolTable* table) = 0;
};
}
