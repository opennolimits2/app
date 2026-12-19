#include "nolimits/formula_element_scanner.hpp"

#include "engine/file_path.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/formula_element_flex_lexer.hpp"
#include "nolimits/formula_element_parser.hpp"
#include "nolimits/formula_element_parser_impl.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr std::int32_t REAL_TOKEN = 0x102;

constexpr std::int32_t IDENTIFIER_TOKEN = 0x103;

constexpr std::array<std::int32_t, 16> PUNCTUATION_TOKENS = {
    0x3d, 0x2b, 0x2d, 0x2a, 0x2f, 0x28, 0x29, 0x5b, 0x5d, 0x7b, 0x7d, 0x2c, 0x106, 0x104, 0x105, 0x107,
};
}

std::int32_t FormulaElementScanner::scan() {
    return engine::FlexLexer::scan(tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> FormulaElementScanner::run_action(std::int32_t action) {
    auto* const text = engine::FlexLexer::text;
    auto const length = static_cast<std::size_t>(engine::FlexLexer::length);
    if (action >= 1 && action <= 16) {
        update_location(text, length);
        return PUNCTUATION_TOKENS[static_cast<std::size_t>(action - 1)];
    }
    switch (action) {
    case 17:
        update_location(text, length);
        value.text = intern_token(text, static_cast<std::size_t>(length));
        return IDENTIFIER_TOKEN;
    case 18:
    case 19:
    case 20:
        update_location(text, length);
        value.number = engine::to_classic_double(text);
        return REAL_TOKEN;
    case 21:
    case 22:
    case 24:
    case 25:
        update_location(text, length);
        return std::nullopt;
    case 23:
        update_location(text, length);
        skip_comment_until('*', '/');
        return std::nullopt;
    case 26:
        report_lexer_error("Syntax error");
        return std::nullopt;
    case 27:
        write_output(text, length);
        return std::nullopt;
    case 29:
        return 0;
    default:
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    }
}

std::int32_t FormulaElementScanner::wrap() {
    return 1;
}

std::int32_t FormulaElementScanner::read_input(char* buffer, std::int32_t size) {
    return parser->read_input(buffer, size);
}

void FormulaElementScanner::write_output(char const*, std::int32_t) {}

void FormulaElementScanner::report_lexer_error(char const* message) {
    engine::lowlevelshader::parser::ParserLocation const error_location = {.line = line, .source_index = parser->source_index};
    parser->record_error(&error_location, message);
}

void FormulaElementScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

char const* FormulaElementScanner::intern_token(char const* text, std::size_t length) {
    return parser->intern_text(text, length, false);
}

FormulaElementScanner::FormulaElementScanner() : ScannerBase(nullptr, nullptr) {}

namespace {
constexpr std::array<std::uint8_t, 256> SCANNER_EQUIVALENCE_CLASSES = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 4, 5, 6, 7, 8, 9, 10, 11,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 1, 13, 1, 14, 1, 1, 1, 15, 16, 17, 16, 18, 16, 16,
    19, 20, 16, 16, 21, 16, 16, 16, 16, 16, 16, 22, 23, 16, 16, 24, 16, 16, 16, 25, 1, 26, 1, 16,
    1, 27, 16, 28, 16, 29, 16, 16, 30, 31, 16, 16, 32, 16, 16, 16, 16, 16, 16, 33, 34, 16, 16, 35,
    16, 16, 16, 36, 1, 37, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<std::int16_t, 51> SCANNER_ACCEPT = {
    0, 25, 25, 28, 26, 25, 24, 6, 7, 4, 2, 12, 3, 26, 5, 20, 21,
    1, 17, 17, 17, 17, 8, 9, 10, 11, 25, 13, 18, 23, 22, 0, 20, 0,
    21, 17, 17, 17, 17, 22, 0, 17, 17, 17, 19, 15, 16, 17, 17, 14, 0,
};

constexpr std::array<std::int16_t, 127> SCANNER_CHECK = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 13, 14, 13, 15, 19, 15, 14, 20, 21, 28,
    52, 15, 32, 36, 32, 28, 19, 37, 20, 21, 32, 33, 15, 33, 36, 38, 28, 41, 37, 42, 43, 32, 47, 48,
    44, 40, 38, 31, 41, 26, 42, 43, 5, 47, 48, 51, 3, 51, 53, 0, 53, 50, 50, 50, 50, 50, 50, 50,
    50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50,
    50, 50, 50, 50, 50, 50, 50,
};

constexpr std::array<std::int16_t, 54> SCANNER_BASE = {
    0, 0, 0, 84, 89, 78, 89, 89, 89, 89, 89, 89, 89, 28, 33, 31, 0, 89,
    0, 27, 24, 22, 89, 89, 89, 89, 75, 89, 35, 89, 0, 63, 40, 52, 0, 0,
    29, 33, 43, 0, 61, 47, 49, 45, 60, 0, 0, 53, 52, 0, 89, 82, 45, 85,
};

constexpr std::array<std::int16_t, 54> SCANNER_DEFAULT_STATE = {
    0, 50, 1, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 51, 50,
    52, 52, 52, 52, 50, 50, 50, 50, 50, 50, 50, 50, 53, 50, 50, 50, 51, 52,
    52, 52, 52, 53, 50, 52, 52, 52, 50, 52, 52, 52, 52, 52, 0, 50, 50, 50,
};

constexpr std::array<std::uint8_t, 38> SCANNER_META = {
    0, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1,
};

constexpr std::array<std::int16_t, 127> SCANNER_NEXT = {
    0, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 18, 19, 20, 18, 18, 18, 21, 18,
    18, 22, 23, 18, 19, 20, 18, 18, 18, 21, 18, 18, 24, 25, 27, 29, 28, 31, 36, 32, 30, 37, 38, 28,
    35, 33, 31, 41, 32, 33, 36, 42, 37, 38, 33, 40, 33, 40, 41, 43, 33, 45, 42, 46, 47, 33, 48, 49,
    44, 44, 43, 28, 45, 26, 46, 47, 26, 48, 49, 34, 50, 34, 39, 50, 39, 3, 50, 50, 50, 50, 50, 50,
    50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50,
    50, 50, 50, 50, 50, 50, 50,
};

constexpr std::array<std::int32_t, 30> SCANNER_END_OF_LINE_RULES = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0,
};
}

engine::FlexTables const& FormulaElementScanner::tables() {
    static constexpr engine::FlexTables TABLES = {
        .equivalence_classes = SCANNER_EQUIVALENCE_CLASSES.data(),
        .accept = SCANNER_ACCEPT.data(),
        .base = SCANNER_BASE.data(),
        .check = SCANNER_CHECK.data(),
        .next = SCANNER_NEXT.data(),
        .default_state = SCANNER_DEFAULT_STATE.data(),
        .meta = SCANNER_META.data(),
        .rule_can_match_end_of_line = SCANNER_END_OF_LINE_RULES.data(),
        .jam_state = 50,
        .first_template_state = 51,
        .end_of_buffer_action = 28,
    };
    return TABLES;
}
}
