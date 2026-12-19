#include "nolimits/formula_parser_reference.hpp"

#include "engine/file_path.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/formula_element_parser_impl.hpp"
#include "nolimits/formula_element_parser_interface.hpp"
#include "nolimits/formula_element_scanner.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

namespace nolimits {
std::string const& FormulaParserReference::error_message() const {
    return object->error_message;
}

bool FormulaParserReference::compile_formula(engine::JobState* job, char const* text, FormulaElementObjects* objects, FormulaSymbolTable* symbol_table) {
    auto* const parser = object.get();
    parser->objects = objects;
    parser->symbol_table = symbol_table;
    parser->job = job;
    objects->clear();
    objects->statements = nullptr;
    parser->scanner_object = std::make_unique<FormulaElementScanner>();
    parser->scanner_object->parser = parser;
    {
        engine::FilePath const empty_path;
        parser->begin_input(text, empty_path);
    }
    auto const parse_result = parser->parse_grammar();
    parser->end_input();
    parser->scanner_object.reset();
    if (parser->has_error) {
        auto* const pending = parser->objects;
        pending->clear();
        pending->statements = nullptr;
    }
    parser->objects = nullptr;
    parser->symbol_table = nullptr;
    parser->job = nullptr;
    if (parse_result != engine::BisonResult::accepted) {
        return false;
    }
    return !parser->has_error;
}
}
