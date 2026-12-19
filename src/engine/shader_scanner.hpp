#pragma once

#include "engine/flex_lexer.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/shader_flex_lexer.hpp"
#include "engine/shader_parser.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>

namespace engine {

struct ShaderScanner : ScannerBase<ShaderFlexLexer> {
    ShaderParserValue value;
    nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    ShaderParser* shader_parser = nullptr;

    ShaderScanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);
};

std::array<std::int32_t, 30> const& shader_scanner_end_of_line_rules();
FlexTables const& shader_scanner_tables();

}
