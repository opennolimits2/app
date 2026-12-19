#include "engine/lowlevelshader/low_level_shader_scanner.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/lowlevelshader/extended_arb_program_flex_lexer.hpp"
#include "engine/string_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <optional>
#include <string>
#include <vector>

namespace engine::lowlevelshader {
namespace {
constexpr std::int32_t end_of_input_action = 63;
constexpr std::int32_t identifier_action = 49;
constexpr std::int32_t integer_action = 50;
constexpr std::int32_t trailing_integer_action = 51;
constexpr std::int32_t first_number_action = 52;
constexpr std::int32_t last_number_action = 54;
constexpr std::int32_t line_directive_action = 55;
constexpr std::int32_t comment_action = 57;
constexpr std::int32_t unexpected_character_action = 60;
constexpr std::int32_t echo_action = 61;
constexpr std::int32_t negative_integer_action = 21;
constexpr std::int32_t IDENTIFIER_TOKEN = 0x121;
constexpr std::int32_t INTEGER_TOKEN = 0x122;
constexpr std::int32_t NUMBER_TOKEN = 0x123;
constexpr std::size_t DIRECTIVE_PREFIX_LENGTH = 5;
constexpr std::size_t TRAILING_CONTEXT_LENGTH = 2;
constexpr std::int32_t skipped_action_first = 56;
constexpr std::int32_t skipped_action_second = 58;
constexpr std::int32_t skipped_action_third = 59;

constexpr std::array<std::int16_t, 64> TOKEN_OF_ACTION = [] {
    std::array<std::int16_t, 64> tokens{};
    constexpr std::array<std::int16_t, 20> LEADING = {0x102, 0x103, 0x104, 0x105, 0x106, 0x107, 0x108, 0x109, 0x10d, 0x10a,
                                                     0x10b, 0x10c, 0x11a, 0x10e, 0x111, 0x10f, 0x110, 0x112, 0x113, 0x114};
    for (std::size_t index = 0; index < LEADING.size(); ++index) {
        tokens[index + 1] = LEADING[index];
    }
    tokens[21] = INTEGER_TOKEN;
    constexpr std::array<std::int16_t, 11> TRAILING = {0x115, 0x116, 0x117, 0x118, 0x119, 0x11b, 0x11c, 0x11f, 0x120, 0x11d, 0x11e};
    for (std::size_t index = 0; index < TRAILING.size(); ++index) {
        tokens[index + 22] = TRAILING[index];
    }
    constexpr std::array<std::int16_t, 15> CHARACTERS = {'=', '<', '>', '.', ',', ';', '{', '}', '[', ']', '(', ')', '+', '-', '*'};
    for (std::size_t index = 0; index < CHARACTERS.size(); ++index) {
        tokens[index + 33] = CHARACTERS[index];
    }
    tokens[48] = '/';
    return tokens;
}();
}

std::int32_t LowLevelShaderScanner::scan() {
    return FlexLexer::scan(low_level_scanner_tables(), [this](std::int32_t action) { return run_action(action); });
}

void LowLevelShaderScanner::less_characters(std::int32_t count) {
    for (auto index = count; index < length; ++index) {
        if (text[index] == '\n') {
            --line;
        }
    }
    *last_accepting_position = hold_character;
    character_pointer = text + count;
    length = count;
    hold_character = *character_pointer;
    *character_pointer = 0;
}

std::optional<std::int32_t> LowLevelShaderScanner::run_action(std::int32_t action) {
    if (action == end_of_input_action) {
        return 0;
    }
    auto const length = static_cast<std::size_t>(FlexLexer::length);
    if (action == line_directive_action) {
        set_current_line_and_file(text, length);
        return std::nullopt;
    }
    if (action == unexpected_character_action) {
        update_location(text, length);
        std::string message("Unexpected character ");
        message.append(text);
        report_lexer_error(message.c_str());
        return std::nullopt;
    }
    if (action == echo_action) {
        write_output(text, length);
        return std::nullopt;
    }
    if (action < 1 || action > skipped_action_third) {
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    }
    update_location(text, length);
    if (action == comment_action) {
        skip_comment_until('*', '/');
        return std::nullopt;
    }
    if (action == skipped_action_first || action == skipped_action_second || action == skipped_action_third) {
        return std::nullopt;
    }
    if (action == identifier_action) {
        if (text[0] == '_') {
            report_error(location.first_line, "underscore identifiers are reserved for internal use");
        }
        value.identifier = intern_token(text, static_cast<std::size_t>(length));
        return IDENTIFIER_TOKEN;
    }
    if (action >= first_number_action && action <= last_number_action) {
        value.number = to_classic_double(text);
        return NUMBER_TOKEN;
    }
    if (action == trailing_integer_action) {
        less_characters(length - static_cast<std::int32_t>(TRAILING_CONTEXT_LENGTH));
    }
    if (action == integer_action || action == trailing_integer_action) {
        value.integer = std::atoi(text);
        return INTEGER_TOKEN;
    }
    if (action == negative_integer_action) {
        value.integer = -1;
    }
    return TOKEN_OF_ACTION[static_cast<std::size_t>(action)];
}

std::int32_t LowLevelShaderScanner::wrap() {
    return 1;
}

std::int32_t LowLevelShaderScanner::read_input(char* buffer, std::int32_t size) {
    return shader_parser->read_input(buffer, size);
}

void LowLevelShaderScanner::write_output(char const*, std::int32_t) {}

void LowLevelShaderScanner::report_lexer_error(char const* message) {
    parser::ParserLocation const error_location = {.line = line, .source_index = shader_parser->source_index};
    shader_parser->record_error(&error_location, message);
}

void LowLevelShaderScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

void LowLevelShaderScanner::report_error(std::int32_t line, char const* message) {
    parser::ParserLocation const error_location = {.line = line, .source_index = shader_parser->source_index};
    shader_parser->record_error(&error_location, message);
}

char const* LowLevelShaderScanner::intern_token(char const* text, std::size_t length) {
    if (length == 0) {
        return empty_identifier();
    }
    return shader_parser->identifier_pool.intern(text);
}

void LowLevelShaderScanner::set_current_line_and_file(char const* text, std::int32_t length) {
    auto const count = length - static_cast<std::int32_t>(DIRECTIVE_PREFIX_LENGTH);
    if (count < 0) {
        return;
    }
    std::string directive(text + DIRECTIVE_PREFIX_LENGTH, static_cast<std::size_t>(count));
    trim(directive);
    std::vector<char> name(directive.size() + 1);
    std::int32_t number = 0;
    name[0] = 0;
    if (std::sscanf(directive.c_str(), "%d %s", &number, name.data()) != 2) {
        Tools::intern_error("Unrecognized yytext in setCurrentLineAndFile");
    }
    auto const name_length = std::strlen(name.data());
    if (name_length < 2) {
        return;
    }
    name[name_length - 1] = 0;
    FilePath path;
    path.set_text(name.data() + 1);
    shader_parser->select_source(path);
    line = number;
}

LowLevelShaderScanner::LowLevelShaderScanner(LowLevelShaderParser* shader_parser)
    : ScannerBase(nullptr, nullptr), shader_parser(shader_parser) {}

std::array<std::int32_t, 64> const& low_level_scanner_end_of_line_rules() {
    static constexpr std::array<std::int32_t, 64> RULES = [] {
        std::array<std::int32_t, 64> flags{};
        flags[55] = 1;
        flags[58] = 1;
        return flags;
    }();
    return RULES;
}
}
