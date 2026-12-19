#pragma once

#include "engine/file_path.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/ly_preprocessor_flex_lexer.hpp"
#include "engine/ly_preprocessor_parser.hpp"
#include "engine/nlvm/parser_location.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace engine {
struct LYPreprocessorScanner : ScannerBase<LYPreprocessorFlexLexer> {
    LYPreprocessorParserValue value{};
    nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    SimpleStringParser* parser = nullptr;

    LYPreprocessorScanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);

    static FlexTables const& tables();
};
}
