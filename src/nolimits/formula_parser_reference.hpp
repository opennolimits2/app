#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/job_state.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_parser_impl.hpp"

#include <iosfwd>
#include <memory>
#include <string>

namespace nolimits {
struct FormulaElementParserImpl;

struct FormulaParserReference {
    std::unique_ptr<FormulaElementParserImpl> object = std::make_unique<FormulaElementParserImpl>();

    std::string const& error_message() const;
    bool compile_formula(engine::JobState* job, char const* text, FormulaElementObjects* objects, FormulaSymbolTable* symbol_table);
};
}
