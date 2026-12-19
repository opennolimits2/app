#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"

#include <cstdint>

namespace nolimits {
struct FormulaElementDivExpr : FormulaElementExpr {
    std::int32_t line;
    FormulaElementASTObject* left;
    FormulaElementASTObject* right;

    double evaluate(FormulaSymbolTable* table) override;
};
}
