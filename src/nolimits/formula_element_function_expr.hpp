#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_expr.hpp"
#include "nolimits/formula_element_param_list.hpp"

#include <cstdint>

namespace nolimits {
struct FormulaElementFunctionExpr : FormulaElementExpr {
    FormulaElementParamList* parameters;
    std::int32_t line;
    std::int32_t function;

    double evaluate(FormulaSymbolTable* table) override;
};
}
