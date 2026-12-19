#pragma once

#include "nolimits/formula_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
template <typename Node>
using FormulaObjectOwner = std::unique_ptr<Node>;

struct FormulaElementCase : FormulaElementASTObject {
    FormulaElementASTObject* low;
    FormulaElementASTObject* high;
    FormulaElementASTObject* body;
    bool low_exclusive;
    bool high_exclusive;
};

void execute_formula_object(FormulaElementASTObject* object, FormulaSymbolTable* table);
}
