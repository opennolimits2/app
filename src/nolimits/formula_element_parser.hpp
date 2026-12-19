#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/job_state.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "nolimits/formula_element_add_expr.hpp"
#include "nolimits/formula_element_assign_stmt.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_case_list.hpp"
#include "nolimits/formula_element_const_expr.hpp"
#include "nolimits/formula_element_div_expr.hpp"
#include "nolimits/formula_element_function_expr.hpp"
#include "nolimits/formula_element_mul_expr.hpp"
#include "nolimits/formula_element_param_list.hpp"
#include "nolimits/formula_element_stmt_list.hpp"
#include "nolimits/formula_element_sub_expr.hpp"
#include "nolimits/formula_element_switch_stmt.hpp"
#include "nolimits/formula_element_unary_minus_expr.hpp"
#include "nolimits/formula_element_var_expr.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iosfwd>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>

namespace nolimits {
struct FormulaElementParserImpl;
struct FormulaElementParserInterface;

struct FormulaSemanticValue {
    bool is_closing_bracket = false;
    double number = 0.0;
    char const* text = nullptr;
    FormulaElementASTObject* node = nullptr;
};

engine::BisonTables const& formula_grammar_tables();
}
