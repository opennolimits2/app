#include "engine/ly_preprocessor_scanner.hpp"

#include "engine/bison_grammar.hpp"
#include "engine/ly_preprocessor_flex_lexer.hpp"
#include "engine/ly_preprocessor_parser.hpp"
#include "engine/preprocessor/preprocessor.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>

namespace engine {
namespace {
constexpr std::int32_t end_of_input_action = 25;

constexpr std::int32_t NUMBER_TOKEN = 0x109;

constexpr std::array<std::int16_t, 22> PLAIN_RULE_TOKENS = {0,    0,    0,    0,    0,    0,     0x28,  0x29,  0x3c,  0x3e,  0x21,
                                                           0x2b, 0x2d, 0x2a, 0x2f, 0x103, 0x102, 0x104, 0x105, 0x107, 0x106, 0x108};
}

std::int32_t LYPreprocessorScanner::scan() {
    return FlexLexer::scan(tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> LYPreprocessorScanner::run_action(std::int32_t action) {
    auto* const text = FlexLexer::text;
    auto const length = static_cast<std::size_t>(FlexLexer::length);
    switch (action) {
    case 1:
    case 3:
    case 4:
        update_location(text, length);
        return std::nullopt;
    case 2:
        update_location(text, length);
        skip_comment_until('*', '/');
        return std::nullopt;
    case 5:
        update_location(text, length);
        value.integer = std::atoi(text);
        return NUMBER_TOKEN;
    case 22:
        report_lexer_error("Syntax error");
        return std::nullopt;
    case 23:
        write_output(text, length);
        return std::nullopt;
    case end_of_input_action:
        return 0;
    default:
        break;
    }
    if (action >= 6 && action < static_cast<std::int32_t>(PLAIN_RULE_TOKENS.size())) {
        update_location(text, length);
        return PLAIN_RULE_TOKENS[static_cast<std::size_t>(action)];
    }
    report_lexer_error("fatal flex scanner internal error--no action found");
    return std::nullopt;
}

std::int32_t LYPreprocessorScanner::wrap() {
    return 1;
}

std::int32_t LYPreprocessorScanner::read_input(char* buffer, std::int32_t size) {
    return parser->read_input(buffer, size);
}

void LYPreprocessorScanner::write_output(char const*, std::int32_t) {}

void LYPreprocessorScanner::report_lexer_error(char const* message) {
    lowlevelshader::parser::ParserLocation const error_location = {.line = line, .source_index = parser->source_index};
    parser->record_error(&error_location, message);
}

void LYPreprocessorScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

LYPreprocessorScanner::LYPreprocessorScanner() : ScannerBase(nullptr, nullptr) {}

namespace {
constexpr std::array<std::uint8_t, 256> SCANNER_EQUIVALENCE_CLASSES = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 2, 4, 1, 1, 1, 1, 5, 1, 6, 7, 8, 9, 1, 10, 1, 11,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 1, 1, 13, 14, 15, 1, 1, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 1, 1, 1, 1, 16,
    1, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 1, 17, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<std::int16_t, 34> SCANNER_ACCEPT = {
    0, 0, 0, 24, 22, 4, 3, 10, 22, 6, 7, 13, 11, 12, 14, 5, 8, 22, 9, 21, 22, 4, 18, 16,
    2, 1, 5, 19, 17, 20, 21, 15, 1, 0,
};

constexpr std::array<std::int16_t, 54> SCANNER_CHECK = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 14, 19, 30, 14, 34, 19,
    30, 26, 21, 20, 18, 17, 16, 15, 8, 7, 5, 3, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33,
};

constexpr std::array<std::int16_t, 35> SCANNER_BASE = {
    0, 0, 0, 35, 36, 32, 36, 19, 27, 36, 36, 36, 36, 36, 10, 19, 16, 15, 14, 7, 10, 24, 36, 36,
    36, 0, 13, 36, 36, 36, 8, 36, 0, 36, 21,
};

constexpr std::array<std::int16_t, 35> SCANNER_DEFAULT_STATE = {
    0, 33, 1, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 34, 33, 33, 33, 33, 33, 33, 34, 0, 33,
};

constexpr std::array<std::uint8_t, 18> SCANNER_META = {
    0, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<std::int16_t, 54> SCANNER_NEXT = {
    0, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 24, 30, 30, 25, 32, 30,
    30, 26, 21, 31, 29, 28, 27, 26, 23, 22, 21, 33, 3, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    33, 33, 33, 33, 33, 33,
};

constexpr std::array<std::int32_t, 24> SCANNER_END_OF_LINE_RULES = {
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
}

FlexTables const& LYPreprocessorScanner::tables() {
    static constexpr FlexTables TABLES = {
        .equivalence_classes = SCANNER_EQUIVALENCE_CLASSES.data(),
        .accept = SCANNER_ACCEPT.data(),
        .base = SCANNER_BASE.data(),
        .check = SCANNER_CHECK.data(),
        .next = SCANNER_NEXT.data(),
        .default_state = SCANNER_DEFAULT_STATE.data(),
        .meta = SCANNER_META.data(),
        .rule_can_match_end_of_line = SCANNER_END_OF_LINE_RULES.data(),
        .jam_state = 33,
        .first_template_state = 34,
        .end_of_buffer_action = 24,
    };
    return TABLES;
}
}
