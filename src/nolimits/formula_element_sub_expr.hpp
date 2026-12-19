#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"

namespace nolimits {
struct FormulaElementSubExpr : FormulaElementExpr {
    FormulaElementASTObject* left;
    FormulaElementASTObject* right;

    double evaluate(FormulaSymbolTable* table) override;
};
}
