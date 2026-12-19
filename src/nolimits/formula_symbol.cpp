#include "nolimits/formula_element.hpp"

#include "nolimits/formula_element_parser.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
FormulaSymbol::FormulaSymbol(char const* name, double symbol_value, FormulaSymbolType symbol_type, bool symbol_built_in)
    : text(name), value(symbol_value), type(symbol_type), built_in(symbol_built_in) {}

FormulaSymbol::FormulaSymbol(std::string const& name, double symbol_value, FormulaSymbolType symbol_type, bool symbol_built_in)
    : text(name), value(symbol_value), type(symbol_type), built_in(symbol_built_in) {}
}
