#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"

namespace nolimits {
struct FormulaElementConstExpr : FormulaElementExpr {
    double value;

    double evaluate(FormulaSymbolTable* table) override;
};
}
