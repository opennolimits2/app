#include "engine/allege.hpp"
#include "engine/render_program_flex_lexer.hpp"
#include "engine/render_program_parser.hpp"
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

namespace engine {

namespace {

constexpr std::int32_t end_of_input_action = 157;
constexpr std::int32_t INTEGER_TOKEN = 0x184;
constexpr std::int32_t NUMBER_TOKEN = 0x183;
constexpr std::int32_t STRING_TOKEN = 0x185;
constexpr std::size_t LINE_DIRECTIVE_PREFIX_LENGTH = 5;
constexpr std::size_t STACK_FILE_NAME_SIZE = 200;

constexpr std::array<std::int16_t, 145> PLAIN_RULE_TOKENS = {
    0x0,   0x102, 0x104, 0x103, 0x105, 0x106, 0x107, 0x108, 0x109, 0x10a, 0x10b, 0x10c, 0x10d, 0x10e, 0x10f, 0x110, 0x111, 0x112,
    0x113, 0x114, 0x115, 0x116, 0x117, 0x118, 0x119, 0x11a, 0x0,   0x11b, 0x11c, 0x11d, 0x11e, 0x11f, 0x120, 0x121, 0x122, 0x123,
    0x124, 0x125, 0x126, 0x127, 0x128, 0x129, 0x12a, 0x12b, 0x12c, 0x12d, 0x12e, 0x130, 0x12f, 0x131, 0x132, 0x133, 0x135, 0x134,
    0x136, 0x137, 0x138, 0x139, 0x13a, 0x13b, 0x13c, 0x13d, 0x13e, 0x0,   0x13f, 0x141, 0x142, 0x143, 0x144, 0x145, 0x146, 0x147,
    0x149, 0x148, 0x14a, 0x14b, 0x14c, 0x14d, 0x14e, 0x14f, 0x150, 0x151, 0x152, 0x153, 0x154, 0x17c, 0x155, 0x156, 0x157, 0x158,
    0x159, 0x15a, 0x15b, 0x15c, 0x15d, 0x15f, 0x15e, 0x161, 0x162, 0x163, 0x164, 0x165, 0x166, 0x167, 0x16e, 0x168, 0x169, 0x16a,
    0x16b, 0x16f, 0x16d, 0x16c, 0x170, 0x171, 0x172, 0x173, 0x174, 0x175, 0x176, 0x177, 0x178, 0x179, 0x0,   0x17a, 0x17b, 0x17d,
    0x17e, 0x17f, 0x0,   0x180, 0x181, 0x77,  0x78,  0x79,  0x7a,  0x160, 0x7b,  0x7d,  0x28,  0x29,  0x2c,  0x2e,  0x3b,  0x3d,
    0x21,
};

struct PrefixedIntegerRule {
    std::int32_t rule = 0;
    std::size_t prefix_length = 0;
    std::int32_t token = 0;
};

constexpr std::array PREFIXED_INTEGER_RULES = {
    PrefixedIntegerRule{.rule = 26, .prefix_length = 5, .token = 0x182},
    PrefixedIntegerRule{.rule = 63, .prefix_length = 6, .token = 0x186},
    PrefixedIntegerRule{.rule = 122, .prefix_length = 3, .token = 0x187},
    PrefixedIntegerRule{.rule = 128, .prefix_length = 4, .token = 0x188},
};

}

std::int32_t RenderProgramScanner::scan() {
    return FlexLexer::scan(render_program_scanner_tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> RenderProgramScanner::run_action(std::int32_t action) {
    auto* const text = FlexLexer::text;
    auto const length = FlexLexer::length;
    if (action >= 1 && action <= 144) {
        update_location(text, static_cast<std::size_t>(length));
        for (auto const& prefixed : PREFIXED_INTEGER_RULES) {
            if (prefixed.rule == action) {
                value.integer = parse_integer(text + prefixed.prefix_length);
                return prefixed.token;
            }
        }
        return PLAIN_RULE_TOKENS[static_cast<std::size_t>(action)];
    }
    switch (action) {
    case 145:
    case 146:
        update_location(text, static_cast<std::size_t>(length));
        value.number = to_classic_double(text);
        return NUMBER_TOKEN;
    case 147:
        update_location(text, static_cast<std::size_t>(length));
        value.integer = parse_integer(text);
        return INTEGER_TOKEN;
    case 148:
        update_location(text, static_cast<std::size_t>(length));
        value.text = parser->intern_text(text, static_cast<std::size_t>(length), true);
        return STRING_TOKEN;
    case 149:
        set_current_line_and_file(text, length);
        return std::nullopt;
    case 150:
    case 152:
    case 153:
        update_location(text, static_cast<std::size_t>(length));
        return std::nullopt;
    case 151:
        update_location(text, static_cast<std::size_t>(length));
        skip_comment_until('*', '/');
        return std::nullopt;
    case 154:
        report_lexer_error("Syntax error");
        return std::nullopt;
    case 155:
        write_output(text, length);
        return std::nullopt;
    case end_of_input_action:
        return 0;
    default:
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    }
}

std::int32_t RenderProgramScanner::wrap() {
    return 1;
}

std::int32_t RenderProgramScanner::read_input(char* buffer, std::int32_t size) {
    return parser->read_input(buffer, size);
}

void RenderProgramScanner::write_output(char const*, std::int32_t) {}

void RenderProgramScanner::report_lexer_error(char const* message) {
    lowlevelshader::parser::ParserLocation const error_location = {.line = line, .source_index = parser->source_index};
    parser->SimpleStringParser::record_error(&error_location, message);
}

void RenderProgramScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

std::int32_t RenderProgramScanner::parse_integer(char const* text) {
    return std::atoi(text);
}

void RenderProgramScanner::set_current_line_and_file(char const* text, std::int32_t length) {
    auto const remaining = length - static_cast<std::int32_t>(LINE_DIRECTIVE_PREFIX_LENGTH);
    if (remaining < 0) {
        return;
    }
    std::string directive(text + LINE_DIRECTIVE_PREFIX_LENGTH, static_cast<std::size_t>(remaining));
    trim(directive);
    auto const size = directive.size() + 1;
    std::array<char, STACK_FILE_NAME_SIZE> stack_name;
    std::vector<char> heap_name;
    auto* name = stack_name.data();
    if (size > STACK_FILE_NAME_SIZE) {
        heap_name.resize(size);
        name = heap_name.data();
    }
    std::int32_t line_number = 0;
    name[0] = 0;
    if (std::sscanf(directive.c_str(), "%d %s", &line_number, name) != 2) {
        Tools::intern_error("Unrecognized yytext in setCurrentLineAndFile");
    }
    auto const name_length = std::strlen(name);
    if (name_length < 2) {
        return;
    }
    name[name_length - 1] = 0;
    FilePath path;
    path.set_text(name + 1);
    parser->select_source(path);
    line = line_number;
}

RenderProgramScanner::RenderProgramScanner() : ScannerBase(nullptr, nullptr) {}

}
