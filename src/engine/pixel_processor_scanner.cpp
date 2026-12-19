#include "engine/parser_impl.hpp"
#include "engine/pixel_processor_flex_lexer.hpp"
#include "engine/pixel_processor_scanner.hpp"
#include "engine/pixel_processor.hpp"

#include "engine/string_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <optional>

namespace engine::pixelprocessor {

namespace {

constexpr std::int32_t end_of_input_action = 28;
constexpr std::int32_t REAL_TOKEN = 0x106;
constexpr std::int32_t INTEGER_TOKEN = 0x107;
constexpr std::int32_t STRING_TOKEN = 0x108;

constexpr std::array<std::int32_t, 16> PUNCTUATION_TOKENS = {
    0x28, 0x29, 0x5b, 0x5d, 0x3d, 0x2c, 0x2e, 0x2b, 0x2d, 0x2a, 0x2f, 0x3b, 0x104, 0x105, 0x102, 0x103,
};

}

std::int32_t PixelProcessorScanner::scan() {
    return FlexLexer::scan(scanner_tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> PixelProcessorScanner::run_action(std::int32_t action) {
    auto* const text = FlexLexer::text;
    auto const length = static_cast<std::size_t>(FlexLexer::length);
    if (action >= 1 && action <= 16) {
        update_location(text, length);
        return PUNCTUATION_TOKENS[static_cast<std::size_t>(action - 1)];
    }
    switch (action) {
    case 17:
    case 18:
        update_location(text, length);
        value.number = to_classic_double(text);
        return REAL_TOKEN;
    case 19:
        update_location(text, length);
        value.integer = std::atoi(text);
        return INTEGER_TOKEN;
    case 20:
    case 23:
    case 24:
        return std::nullopt;
    case 21:
        skip_comment_until('*', '/');
        return std::nullopt;
    case 22:
        update_location(text, length);
        value.text = intern_token(text, static_cast<std::size_t>(length));
        return STRING_TOKEN;
    case 25:
        report_lexer_error("Syntax error");
        return std::nullopt;
    case 26:
        write_output(text, length);
        return std::nullopt;
    case end_of_input_action:
        return 0;
    default:
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    }
}

std::int32_t PixelProcessorScanner::wrap() {
    return 1;
}

std::int32_t PixelProcessorScanner::read_input(char* buffer, std::int32_t size) {
    return parser->read_input(buffer, size);
}

void PixelProcessorScanner::write_output(char const*, std::int32_t) {}

void PixelProcessorScanner::report_lexer_error(char const* message) {
    lowlevelshader::parser::ParserLocation const error_location = {.line = line, .source_index = parser->source_index};
    parser->record_error(&error_location, message);
}

void PixelProcessorScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

char const* PixelProcessorScanner::intern_token(char const* text, std::size_t length) {
    return parser->intern_text(text, length, false);
}

PixelProcessorScanner::PixelProcessorScanner() : ScannerBase(nullptr, nullptr) {}

}
