#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"

#include <cstdint>

namespace nolimits {
struct FormulaElementVarExpr : FormulaElementExpr {
    std::int32_t variable_index;

    double evaluate(FormulaSymbolTable* table) override;
};
}
