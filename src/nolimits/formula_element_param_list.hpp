#pragma once

#include "nolimits/formula_element.hpp"

#include <vector>

namespace nolimits {
struct FormulaElementParamList : FormulaElementASTObject {
    std::vector<FormulaElementASTObject*> parameters;

    ~FormulaElementParamList() override;
};
}
