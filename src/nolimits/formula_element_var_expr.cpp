#include "nolimits/formula_element_var_expr.hpp"

#include "engine/allege.hpp"
#include "engine/text_format.hpp"

namespace nolimits {
double FormulaElementVarExpr::evaluate(FormulaSymbolTable* table) {
    if (!table->is_valid_symbol_index(variable_index)) {
        engine::Tools::intern_error("In formula element");
    }
    return table->symbols[variable_index].value;
}
}
