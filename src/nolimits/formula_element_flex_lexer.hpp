#pragma once

#include "engine/flex_lexer.hpp"
#include "nolimits/formula_element_ast.hpp"

namespace nolimits {
struct FormulaElementFlexLexer : engine::FlexLexer {
    using engine::FlexLexer::FlexLexer;
};
}
