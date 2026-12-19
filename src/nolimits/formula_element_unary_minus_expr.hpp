#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"

namespace nolimits {
struct FormulaElementUnaryMinusExpr : FormulaElementExpr {
    FormulaElementASTObject* operand;

    double evaluate(FormulaSymbolTable* table) override;
};
}
