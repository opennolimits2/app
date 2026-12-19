#pragma once

#include "engine/flex_lexer.hpp"
#include "engine/lowlevelshader/extended_arb_program_flex_lexer.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_value.hpp"
#include "engine/nlvm/parser_location.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>

namespace engine::lowlevelshader {

struct LowLevelShaderScanner : ScannerBase<ExtendedARBProgramFlexLexer> {
    parser::ParserValue value;
    nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    LowLevelShaderParser* shader_parser = nullptr;

    explicit LowLevelShaderScanner(LowLevelShaderParser* shader_parser);

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);
    void report_error(std::int32_t line, char const* message);
    char const* intern_token(char const* text, std::size_t length);
    void set_current_line_and_file(char const* text, std::int32_t length);
    void less_characters(std::int32_t count);
};

std::array<std::int32_t, 64> const& low_level_scanner_end_of_line_rules();

FlexTables const& low_level_scanner_tables();

}
