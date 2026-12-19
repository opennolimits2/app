#pragma once

#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_ast.hpp"

#include <vector>

namespace nolimits {
struct FormulaElementCaseList : FormulaElementASTObject {
    std::vector<FormulaElementCase*> cases;

    ~FormulaElementCaseList() override;
};
}
