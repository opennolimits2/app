#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "nolimits/formula_element_ast.hpp"
#include "nolimits/formula_element_flex_lexer.hpp"
#include "nolimits/formula_element_parser.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace nolimits {
struct FormulaElementParserImpl;

struct FormulaElementScanner : engine::ScannerBase<FormulaElementFlexLexer> {
    FormulaSemanticValue value{};
    engine::nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    FormulaElementParserImpl* parser = nullptr;

    FormulaElementScanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);
    char const* intern_token(char const* text, std::size_t length);

private:
    static engine::FlexTables const& tables();
};
}
