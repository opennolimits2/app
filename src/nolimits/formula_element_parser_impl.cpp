#include "nolimits/formula_element_parser_impl.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/formula_element_parser.hpp"
#include "nolimits/formula_element_scanner.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
struct FunctionDefinition {
    char const* name;
    std::int32_t function;
    std::size_t parameter_count;
};

constexpr std::array<FunctionDefinition, 16> FUNCTION_DEFINITIONS = {{
    {"sin", 1, 1},
    {"cos", 2, 1},
    {"tan", 3, 1},
    {"asin", 4, 1},
    {"acos", 5, 1},
    {"atan", 6, 1},
    {"atan2", 7, 2},
    {"min", 8, 2},
    {"max", 9, 2},
    {"sqrt", 10, 1},
    {"abs", 11, 1},
    {"pwr", 12, 2},
    {"sign", 13, 1},
    {"rnd", 14, 1},
    {"int", 15, 1},
    {"log", 16, 1},
}};
}

engine::lowlevelshader::parser::ParserLocation FormulaElementParserImpl::location_at(std::int32_t line) const {
    return {.line = line, .source_index = source_index};
}

FormulaElementParserImpl::~FormulaElementParserImpl() = default;

FormulaElementScanner* FormulaElementParserImpl::scanner() const {
    return scanner_object.get();
}

void FormulaElementParserImpl::report_error(std::int32_t line, char const* message) {
    auto const location = location_at(line);
    record_error(&location, message);
}

void FormulaElementParserImpl::set_statements(FormulaElementASTObject* statements) {
    objects->statements = statements;
}

FormulaObjectOwner<FormulaElementFunctionExpr> FormulaElementParserImpl::look_up_function(std::int32_t line, char const* name, FormulaElementParamList* parameters) {
    auto const location = location_at(line);
    for (auto const& definition : FUNCTION_DEFINITIONS) {
        if (engine::compare_case_insensitive(name, definition.name) != 0) {
            continue;
        }
        if (parameters == nullptr) {
            SimpleStringParser::report_error(&location,"variable '%s' is a function", name);
            return {};
        }
        auto const count = parameters->parameters.size();
        if (count > definition.parameter_count) {
            SimpleStringParser::report_error(&location,"Too many parameters for function '%s'", name);
            return {};
        }
        if (count < definition.parameter_count) {
            SimpleStringParser::report_error(&location,"Not enough parameters for function '%s'", name);
            return {};
        }
        auto node = std::make_unique<FormulaElementFunctionExpr>();
        node->parameters = parameters;
        node->line = line;
        node->function = definition.function;
        return node;
    }
    if (parameters != nullptr) {
        SimpleStringParser::report_error(&location, "Unknown function: '%s'", name);
    }
    return {};
}

std::int32_t FormulaElementParserImpl::declare_symbol(std::int32_t line, char const* name, bool assigns) {
    look_up_function(line, name, nullptr);
    if (has_error) {
        return -1;
    }
    auto& symbols = symbol_table->symbols;
    auto const count = symbols.size();
    if (count > INT32_MAX) {
        engine::throw_runtime_exception("Too many variables");
    }
    auto const location = location_at(line);
    auto reported = false;
    for (std::size_t index = 0; index < count; ++index) {
        auto const& symbol = symbols[index];
        if (engine::compare_case_insensitive(name, symbol.text.c_str()) != 0) {
            continue;
        }
        auto const type = symbol.type;
        if (assigns) {
            if (type == FormulaSymbolType::question) {
                return -1;
            }
            if (type == FormulaSymbolType::output || type == FormulaSymbolType::variable) {
                return static_cast<std::int32_t>(index);
            }
            SimpleStringParser::report_error(&location,"Constant '%s' is read-only", name);
            reported = true;
            continue;
        }
        if (type == FormulaSymbolType::constant || type == FormulaSymbolType::variable || type == FormulaSymbolType::question) {
            return static_cast<std::int32_t>(index);
        }
        SimpleStringParser::report_error(&location, "Output-Variable '%s' is write-only", name);
        reported = true;
    }
    if (reported) {
        return -1;
    }
    if (!assigns) {
        SimpleStringParser::report_error(&location, "Variable '%s' was not initialized", name);
    }
    FormulaSymbol symbol(name, 0.0, FormulaSymbolType::variable, 0);
    symbols.emplace_back(std::move(symbol));
    auto const new_count = symbols.size();
    if (new_count > INT32_MAX) {
        engine::throw_runtime_exception("Too many variables");
    }
    return static_cast<std::int32_t>(new_count - 1);
}

FormulaElementStmtList* FormulaElementParserImpl::add_statement(FormulaElementASTObject* statement, FormulaElementStmtList* list) {
    if (statement != nullptr) {
        list->statements.insert(list->statements.begin(), statement);
    }
    return list;
}

FormulaElementParamList* FormulaElementParserImpl::add_parameter(FormulaElementASTObject* parameter, FormulaElementParamList* list) {
    list->parameters.insert(list->parameters.begin(), parameter);
    return list;
}

FormulaElementCaseList* FormulaElementParserImpl::add_case(FormulaElementCase* entry, FormulaElementCaseList* list) {
    list->cases.insert(list->cases.begin(), entry);
    return list;
}
}
