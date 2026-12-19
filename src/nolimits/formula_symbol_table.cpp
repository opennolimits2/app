#include "nolimits/formula_element.hpp"

#include "engine/text_format.hpp"
#include "nolimits/formula_element_ast.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
bool FormulaSymbolTable::is_valid_symbol_index(std::int32_t index) const {
    if (index < 0) {
        return false;
    }
    return symbols.size() > static_cast<std::size_t>(index);
}

void FormulaSymbolTable::set_formula_error_text(char const* format, std::int32_t line) {
    if (!error_text.empty()) {
        return;
    }
    engine::format_text(error_text, format, line);
}
}
