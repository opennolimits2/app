#include "nolimits/formula_element_const_expr.hpp"

namespace nolimits {
double FormulaElementConstExpr::evaluate(FormulaSymbolTable*) {
    return value;
}
}
