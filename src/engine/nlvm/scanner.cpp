#include "engine/nlvm/scanner.hpp"

#include "engine/flex_lexer.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/vm_flex_lexer.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>

namespace engine::nlvm {
namespace {
enum class RuleType {
    unused,
    token,
    reserved_token,
    symbol_token,
    undocumented_class,
    skip,
    comment,
    syntax_error,
    echo,
};

struct ScannerRule {
    RuleType type = RuleType::unused;
    std::int16_t token = 0;
};

constexpr std::int32_t end_of_input_action = 129;

constexpr std::array<ScannerRule, 128> SCANNER_RULES = [] {
    std::array<ScannerRule, 128> rules{};
    constexpr std::array<std::int16_t, 52> LEADING_TOKENS = {
        0x7b,  0x7d,  0x28,  0x29,  0x2e,  0x3b,  0x2c,  0x3f,  0x3a,  0x3d,  0x2b,  0x2d,  0x2a,  0x25,  0x2f,  0x3e,  0x3c,  0x21,
        0x26,  0x7c,  0x7e,  0x5e,  0x5b,  0x5d,  0x141, 0x142, 0x144, 0x143, 0x146, 0x145, 0x147, 0x148, 0x149, 0x14a, 0x14d, 0x14e,
        0x14f, 0x150, 0x151, 0x155, 0x157, 0x156, 0x14c, 0x14b, 0x152, 0x153, 0x154, 0x10f, 0x131, 0x13e, 0x121, 0x107,
    };
    for (std::size_t index = 0; index < LEADING_TOKENS.size(); ++index) {
        rules[index + 1] = {.type = RuleType::token, .token = LEADING_TOKENS[index]};
    }
    constexpr std::array<std::int16_t, 55> KEYWORD_TOKENS = {
        0x107, 0x109, 0x132, 0x124, 0x114, 0x10e, 0x13b, 0x117, 0x11c, 0x115, 0x140, 0x113, 0x125, 0x108, 0x111, 0x135, 0x10b, 0x112, 0x123,
        0x102, 0x10a, 0x10c, 0x10d, 0x110, 0x116, 0x118, 0x119, 0x11a, 0x11b, 0x11d, 0x11e, 0x11f, 0x120, 0x122, 0x126, 0x127, 0x128, 0x129,
        0x12a, 0x12b, 0x12c, 0x12d, 0x12e, 0x12f, 0x130, 0x133, 0x134, 0x136, 0x137, 0x138, 0x139, 0x13a, 0x13c, 0x13d, 0x13f,
    };
    for (std::size_t index = 0; index < KEYWORD_TOKENS.size(); ++index) {
        rules[index + 53] = {.type = RuleType::token, .token = KEYWORD_TOKENS[index]};
    }
    constexpr std::array<std::size_t, 19> RESERVED_ACTIONS = {73, 74, 75, 76, 78, 79, 80, 81, 84, 91, 92, 97, 100, 102, 103, 104, 105, 106, 107};
    for (auto const action : RESERVED_ACTIONS) {
        rules[action].type = RuleType::reserved_token;
    }
    rules[108] = {.type = RuleType::undocumented_class};
    constexpr std::array<std::int16_t, 4> OPERATOR_TOKENS = {0x104, 0x106, 0x105, 0x103};
    for (std::size_t index = 0; index < OPERATOR_TOKENS.size(); ++index) {
        rules[index + 109] = {.type = RuleType::token, .token = OPERATOR_TOKENS[index]};
    }
    constexpr std::array<std::int16_t, 9> SYMBOL_TOKENS = {0x15b, 0x15a, 0x159, 0x158, 0x15c, 0x15c, 0x15c, 0x15d, 0x15e};
    for (std::size_t index = 0; index < SYMBOL_TOKENS.size(); ++index) {
        rules[index + 113] = {.type = RuleType::symbol_token, .token = SYMBOL_TOKENS[index]};
    }
    rules[122] = {.type = RuleType::skip};
    rules[123] = {.type = RuleType::comment};
    rules[124] = {.type = RuleType::skip};
    rules[125] = {.type = RuleType::skip};
    rules[126] = {.type = RuleType::syntax_error};
    rules[127] = {.type = RuleType::echo};
    return rules;
}();
}

Scanner::Scanner() : NLVMFlexLexer(nullptr, nullptr) {}

std::int32_t Scanner::scan() {
    return FlexLexer::scan(tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> Scanner::run_action(std::int32_t action) {
    if (action == end_of_input_action) {
        return 0;
    }
    auto const rule = action > 0 && action < static_cast<std::int32_t>(SCANNER_RULES.size()) ? SCANNER_RULES[static_cast<std::size_t>(action)]
                                                                                               : ScannerRule{};
    if (rule.type == RuleType::unused) {
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    }
    if (rule.type == RuleType::syntax_error) {
        report_lexer_error("Syntax error");
        return std::nullopt;
    }
    if (rule.type == RuleType::echo) {
        write_output(text, length);
        return std::nullopt;
    }
    update_location(text, static_cast<std::size_t>(length));
    switch (rule.type) {
    case RuleType::skip:
        return std::nullopt;
    case RuleType::undocumented_class:
        set_documented(false);
        return std::nullopt;
    case RuleType::comment:
        skip_comment();
        return std::nullopt;
    case RuleType::reserved_token:
        report_reserved_word(text);
        return rule.token;
    case RuleType::symbol_token:
        token_symbol = intern_token(text, static_cast<std::size_t>(length));
        return rule.token;
    default:
        return rule.token;
    }
}

std::int32_t Scanner::wrap() {
    return 1;
}

std::int32_t Scanner::read_input(char* buffer, std::int32_t size) {
    auto const& source_text = context->source->text;
    auto const* const text = source_text.data() + context->read_position;
    auto const remaining = static_cast<std::int32_t>(source_text.data() + source_text.size() - text);
    auto const count = std::min(remaining, size);
    if (count != 0) {
        std::memcpy(buffer, text, static_cast<std::size_t>(count));
        context->read_position += static_cast<std::size_t>(count);
    }
    return count;
}

void Scanner::write_output(char const*, std::int32_t) {}

void Scanner::advance_position(std::int32_t character) {
    auto const byte = static_cast<std::uint8_t>(character);
    if (byte == '\r') {
        return;
    }
    if (byte == '\n') {
        line = line + 1;
        column = 1;
        return;
    }
    column = column + 1;
}

void Scanner::update_location(char const* text, std::size_t length) {
    auto const first_line = line;
    auto const newline_count = static_cast<std::int32_t>(std::count(text, text + length, '\n'));
    if (FlexLexer::line == first_line + newline_count) {
        token_location.first_line = first_line;
        token_location.first_column = column;
    } else {
        token_location.first_line = FlexLexer::line;
        token_location.first_column = 0;
    }
    for (std::size_t index = 0; index < length; ++index) {
        advance_position(static_cast<std::uint8_t>(text[index]));
    }
}

Symbol* Scanner::intern_token(char const* text, std::size_t length) {
    auto* const parser_context = context;
    auto* const source = parser_context->source.get();
    source->token_text.assign(text, length);
    return parser_context->compiler->intern_string(source->token_text);
}

void Scanner::report_reserved_word(char const* text) {
    auto const location = SourceLocation{.line = token_location.first_line, .column = token_location.first_column};
    context->compiler->add_error(CompilerMessageCode::reserved_keyword_not_implemented, text, location);
}

void Scanner::set_documented(bool documented) {
    context->documented = documented;
    if (auto* const result = context->result) {
        result->documented = documented;
    }
}

void Scanner::skip_comment() {
    auto character = input_character();
    if (character == 0) {
        report_unterminated_comment();
        return;
    }
    advance_position(character);
    if (character == '*') {
        read_documentation_comment();
        return;
    }
    for (;;) {
        character = input_character();
        if (character == 0) {
            report_unterminated_comment();
            return;
        }
        advance_position(character);
        if (character != '*') {
            continue;
        }
        character = input_character();
        if (character == 0) {
            report_unterminated_comment();
            return;
        }
        advance_position(character);
        if (character == '/') {
            return;
        }
    }
}

void Scanner::read_documentation_comment() {
    context->source->extras.reset();
    auto character = input_character();
    while (character != 0) {
        advance_position(character);
        if (character == '*') {
            context->source->extras.texts[0].push_back('*');
            character = input_character();
            if (character == 0) {
                break;
            }
            advance_position(character);
            if (character == '/') {
                return;
            }
        }
        auto const byte = static_cast<std::uint8_t>(character);
        auto const stored = byte != '\n' && byte < 0x21 ? ' ' : character;
        context->source->extras.texts[0].push_back(static_cast<char>(stored));
        character = input_character();
    }
    report_unterminated_comment();
}

void Scanner::report_unterminated_comment() {
    auto const location = SourceLocation{.line = token_location.first_line, .column = token_location.first_column};
    context->compiler->add_error(CompilerMessageCode::syntax_error_with_text, "File ends in multi-line comment", location);
    unput_character(0, text);
}

void Scanner::report_lexer_error(char const* message) {
    auto const location = SourceLocation{.line = FlexLexer::line, .column = FlexLexer::line == line ? column : 0};
    auto* const compiler = context->compiler;
    if (compare_case_insensitive(message, "syntax error") != 0) {
        compiler->add_internal_error(message, location);
        return;
    }
    auto const* const text = FlexLexer::text;
    auto const length = std::strlen(text);
    if (length == 0) {
        compiler->add_error(CompilerMessageCode::syntax_error, nullptr, location);
        return;
    }
    if (length != 1) {
        compiler->add_error(CompilerMessageCode::syntax_error_with_text, text, location);
        return;
    }
    auto const character = static_cast<signed char>(text[0]);
    if (character < 0) {
        compiler->add_error(CompilerMessageCode::syntax_error_with_text, "Unexpected character detected", location);
        return;
    }
    auto description = std::string("Unexpected character detected '");
    description.push_back(text[0]);
    description.append("' (ASCII decimal code =");
    description.append(std::to_string(static_cast<std::int32_t>(character)));
    description.push_back(')');
    compiler->add_error(CompilerMessageCode::syntax_error_with_text, description.c_str(), location);
}

namespace {
constexpr std::array<std::uint8_t, 256> SCANNER_EQUIVALENCE_CLASSES = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 2, 4, 5, 1, 1, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
    17, 18, 18, 18, 18, 18, 18, 18, 18, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
    32, 33, 34, 32, 35, 32, 36, 32, 32, 32, 32, 37, 38, 32, 32, 39, 40, 32, 32, 41, 42, 43, 44, 32,
    1, 45, 46, 47, 48, 49, 50, 51, 52, 53, 32, 54, 55, 56, 57, 58, 59, 32, 60, 61, 62, 63, 64, 65,
    66, 67, 68, 69, 70, 71, 72, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<std::int16_t, 420> SCANNER_ACCEPT = {
    0, 125, 125, 128, 126, 125, 124, 18, 126, 14, 19, 126, 3, 4, 13, 11, 7, 12, 5, 15, 115, 115, 9, 6,
    17, 10, 16, 8, 126, 116, 23, 24, 22, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116,
    116, 116, 1, 20, 2, 21, 125, 26, 0, 121, 0, 37, 30, 40, 0, 0, 35, 31, 38, 32, 39, 118, 123, 122,
    36, 119, 114, 0, 115, 0, 115, 33, 28, 25, 27, 34, 0, 0, 0, 116, 43, 42, 116, 116, 116, 116, 116, 116,
    116, 116, 116, 64, 116, 116, 116, 116, 116, 116, 116, 116, 116, 61, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116,
    116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 41, 29, 120, 0, 118, 122, 118, 0, 119, 114, 0, 117,
    113, 45, 46, 44, 0, 0, 0, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116,
    65, 116, 116, 116, 116, 116, 116, 51, 116, 116, 89, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116, 116,
    116, 116, 116, 116, 116, 105, 106, 116, 116, 116, 0, 118, 0, 118, 0, 119, 117, 113, 47, 0, 0, 0, 0, 0,
    116, 52, 116, 54, 116, 69, 74, 116, 58, 116, 116, 116, 116, 116, 62, 116, 116, 116, 116, 116, 116, 81, 116, 116,
    116, 116, 116, 87, 116, 90, 116, 116, 116, 116, 116, 116, 97, 116, 116, 116, 116, 116, 116, 101, 116, 116, 59, 50,
    116, 116, 0, 118, 0, 0, 0, 0, 0, 116, 116, 66, 116, 75, 48, 76, 116, 116, 116, 116, 60, 71, 56, 116,
    116, 116, 116, 84, 116, 116, 116, 116, 92, 116, 116, 116, 116, 116, 55, 116, 99, 116, 116, 102, 116, 116, 63, 0,
    0, 109, 0, 0, 116, 116, 116, 116, 116, 57, 116, 116, 79, 116, 116, 83, 116, 116, 88, 116, 116, 116, 116, 96,
    49, 98, 68, 116, 103, 116, 116, 0, 0, 0, 0, 116, 53, 73, 116, 70, 77, 78, 80, 116, 116, 116, 116, 93,
    94, 116, 116, 116, 116, 0, 0, 0, 0, 72, 67, 116, 116, 116, 91, 116, 116, 116, 107, 0, 0, 0, 0, 116,
    116, 86, 95, 116, 104, 0, 0, 0, 0, 82, 85, 116, 0, 0, 111, 0, 116, 0, 0, 0, 100, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 112, 108, 0, 0, 110, 0,
};

constexpr std::array<std::int16_t, 425> SCANNER_BASE = {
    0, 0, 0, 523, 524, 520, 524, 499, 68, 498, 67, 477, 524, 524, 496, 63, 524, 62, 60, 70, 65, 73, 524, 524,
    72, 495, 74, 524, 75, 0, 473, 524, 493, 468, 46, 71, 49, 64, 79, 60, 83, 455, 72, 82, 91, 463, 94, 27,
    57, 459, 524, 77, 524, 524, 508, 524, 120, 524, 506, 524, 524, 524, 130, 140, 524, 524, 524, 524, 524, 135, 524, 0,
    524, 146, 152, 161, 524, 0, 173, 486, 524, 524, 524, 127, 450, 448, 453, 0, 524, 524, 443, 445, 453, 96, 119, 456,
    455, 442, 448, 434, 435, 433, 439, 436, 434, 431, 428, 432, 426, 0, 428, 132, 429, 423, 419, 428, 433, 419, 433, 139,
    433, 137, 420, 432, 417, 422, 417, 149, 160, 413, 151, 419, 524, 524, 524, 198, 524, 0, 200, 207, 524, 524, 196, 215,
    165, 524, 524, 449, 425, 200, 411, 406, 412, 421, 416, 419, 106, 416, 402, 400, 174, 415, 413, 409, 408, 395, 410, 409,
    0, 390, 403, 393, 116, 401, 387, 399, 396, 393, 0, 390, 384, 394, 388, 377, 378, 384, 376, 374, 376, 373, 385, 371,
    385, 370, 372, 372, 379, 0, 0, 379, 381, 370, 220, 223, 230, 524, 234, 238, 524, 524, 524, 369, 365, 389, 376, 355,
    359, 369, 363, 0, 361, 0, 0, 363, 0, 353, 351, 359, 348, 355, 0, 352, 359, 352, 344, 345, 344, 0, 354, 342,
    341, 355, 339, 0, 334, 0, 352, 336, 350, 349, 344, 339, 0, 331, 328, 336, 328, 340, 334, 0, 320, 323, 0, 0,
    321, 333, 240, 243, 314, 333, 341, 318, 351, 331, 330, 0, 311, 0, 0, 0, 316, 317, 322, 322, 0, 314, 0, 319,
    314, 310, 303, 0, 307, 313, 313, 299, 0, 309, 297, 311, 310, 299, 0, 308, 0, 302, 293, 291, 298, 297, 0, 288,
    285, 524, 290, 285, 298, 287, 294, 279, 279, 0, 279, 272, 0, 291, 288, 0, 289, 290, 0, 276, 284, 283, 269, 0,
    0, 0, 0, 272, 0, 280, 273, 278, 270, 272, 263, 261, 0, 0, 273, 0, 0, 0, 0, 264, 271, 272, 258, 0,
    0, 268, 259, 258, 265, 280, 263, 254, 258, 0, 0, 239, 234, 242, 0, 242, 236, 225, 0, 229, 228, 233, 227, 221,
    231, 0, 0, 212, 0, 224, 216, 216, 230, 0, 0, 226, 219, 226, 524, 215, 220, 210, 204, 215, 0, 210, 209, 199,
    196, 187, 215, 175, 154, 128, 524, 524, 135, 95, 524, 524, 293, 298, 300, 305, 123,
};

constexpr std::array<std::int16_t, 597> SCANNER_CHECK = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 8, 10, 15, 17, 18, 18, 47, 20, 19, 20, 20, 17, 15, 19, 47, 21, 10, 21, 21, 19, 24, 24, 20,
    26, 26, 36, 51, 20, 28, 48, 21, 34, 20, 34, 36, 21, 39, 8, 28, 28, 34, 20, 48, 35, 42, 39, 37,
    20, 42, 21, 35, 38, 56, 35, 424, 21, 35, 37, 20, 38, 40, 38, 42, 44, 38, 62, 40, 40, 43, 38, 63,
    417, 43, 46, 51, 63, 83, 83, 44, 69, 69, 44, 156, 46, 46, 93, 46, 93, 46, 56, 73, 73, 69, 69, 74,
    156, 74, 74, 172, 62, 75, 172, 75, 73, 73, 75, 75, 94, 94, 74, 416, 69, 69, 413, 74, 78, 111, 78, 78,
    119, 111, 111, 73, 73, 119, 121, 121, 144, 74, 127, 78, 130, 128, 130, 74, 78, 127, 135, 412, 135, 142, 142, 135,
    135, 138, 138, 139, 144, 139, 78, 128, 139, 139, 411, 128, 78, 149, 138, 138, 143, 143, 149, 160, 160, 202, 202, 149,
    203, 203, 204, 410, 204, 409, 143, 204, 204, 138, 138, 206, 206, 408, 203, 207, 207, 266, 266, 407, 267, 267, 406, 405,
    403, 143, 402, 401, 400, 207, 399, 397, 396, 203, 267, 395, 392, 391, 390, 389, 387, 384, 383, 382, 381, 380, 379, 377,
    207, 376, 375, 373, 372, 267, 420, 420, 420, 420, 420, 421, 421, 371, 421, 421, 422, 422, 423, 368, 423, 423, 423, 367,
    366, 365, 364, 363, 362, 361, 358, 357, 356, 355, 350, 347, 346, 345, 344, 343, 342, 341, 339, 334, 333, 332, 331, 329,
    328, 326, 325, 323, 322, 320, 319, 318, 317, 316, 315, 314, 312, 311, 309, 308, 307, 306, 305, 303, 301, 300, 299, 298,
    297, 295, 294, 293, 292, 290, 289, 288, 287, 285, 283, 282, 281, 280, 276, 274, 273, 272, 271, 270, 269, 268, 265, 264,
    261, 260, 258, 257, 256, 255, 254, 253, 251, 250, 249, 248, 247, 246, 244, 242, 241, 240, 239, 238, 236, 235, 234, 233,
    232, 231, 229, 228, 227, 226, 225, 223, 220, 218, 217, 216, 215, 214, 213, 212, 211, 201, 200, 199, 196, 195, 194, 193,
    192, 191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 181, 180, 179, 177, 176, 175, 174, 173, 171, 170, 169, 167, 166,
    165, 164, 163, 162, 161, 159, 158, 157, 155, 154, 153, 152, 151, 150, 148, 147, 131, 129, 126, 125, 124, 123, 122, 120,
    118, 117, 116, 115, 114, 113, 112, 110, 108, 107, 106, 105, 104, 103, 102, 101, 100, 99, 98, 97, 96, 95, 92, 91,
    90, 86, 85, 84, 79, 58, 54, 49, 45, 41, 33, 32, 30, 25, 14, 11, 9, 7, 5, 3, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
};

constexpr std::array<std::int16_t, 597> SCANNER_NEXT = {
    0, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
    27, 28, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 30, 4, 31, 32, 33, 34, 35,
    36, 37, 38, 39, 29, 40, 29, 41, 29, 42, 43, 44, 45, 46, 47, 29, 48, 49, 29, 29, 29, 50, 51, 52,
    53, 57, 60, 65, 67, 69, 69, 127, 73, 70, 74, 74, 68, 66, 71, 128, 73, 61, 78, 78, 72, 79, 80, 75,
    82, 83, 98, 132, 76, 84, 129, 75, 91, 77, 92, 99, 76, 107, 58, 85, 86, 93, 75, 130, 94, 113, 108, 100,
    76, 114, 75, 95, 102, 57, 96, 144, 76, 97, 101, 77, 103, 109, 104, 115, 118, 105, 134, 110, 111, 116, 106, 419,
    418, 117, 122, 133, 62, 146, 147, 119, 69, 69, 120, 221, 123, 124, 154, 125, 155, 126, 58, 138, 138, 135, 136, 73,
    222, 74, 74, 238, 63, 142, 239, 142, 139, 140, 143, 143, 156, 157, 75, 417, 135, 136, 416, 141, 73, 173, 78, 78,
    183, 174, 175, 139, 140, 184, 186, 187, 209, 75, 193, 75, 199, 195, 200, 141, 76, 194, 202, 415, 202, 143, 143, 203,
    203, 138, 138, 206, 209, 206, 75, 196, 207, 207, 414, 197, 76, 212, 204, 205, 143, 143, 213, 226, 227, 203, 203, 214,
    203, 203, 266, 413, 266, 412, 208, 267, 267, 204, 205, 207, 207, 411, 136, 207, 207, 267, 267, 410, 267, 267, 409, 408,
    407, 208, 406, 405, 404, 140, 403, 402, 401, 136, 205, 400, 399, 398, 397, 396, 395, 394, 393, 392, 391, 390, 389, 388,
    140, 387, 386, 385, 384, 205, 56, 56, 56, 56, 56, 62, 62, 383, 62, 62, 87, 87, 137, 382, 137, 137, 137, 381,
    380, 379, 378, 377, 376, 375, 374, 373, 372, 371, 370, 369, 368, 367, 366, 365, 364, 363, 362, 361, 360, 359, 358, 357,
    356, 355, 354, 353, 352, 351, 350, 349, 348, 347, 346, 345, 344, 343, 342, 341, 340, 339, 338, 337, 336, 335, 334, 333,
    332, 331, 330, 329, 328, 327, 326, 325, 324, 323, 322, 321, 320, 319, 318, 317, 316, 315, 314, 313, 312, 311, 310, 309,
    308, 307, 306, 305, 304, 303, 302, 301, 300, 299, 298, 297, 296, 295, 294, 293, 292, 291, 290, 289, 288, 287, 286, 285,
    284, 283, 282, 281, 280, 279, 278, 277, 276, 275, 274, 273, 272, 271, 270, 269, 268, 265, 264, 263, 262, 261, 260, 259,
    258, 257, 256, 255, 254, 253, 252, 251, 250, 249, 248, 247, 246, 245, 244, 243, 242, 241, 240, 237, 236, 235, 234, 233,
    232, 231, 230, 229, 228, 225, 224, 223, 220, 219, 218, 217, 216, 215, 211, 210, 201, 198, 192, 191, 190, 189, 188, 185,
    182, 181, 180, 179, 178, 177, 176, 172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162, 161, 160, 159, 158, 153, 152,
    151, 150, 149, 148, 145, 419, 54, 131, 121, 112, 90, 89, 88, 81, 64, 63, 59, 55, 54, 419, 3, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
};

constexpr std::array<std::int16_t, 425> SCANNER_DEFAULT_STATE = {
    0, 419, 1, 419, 419, 419, 419, 419, 420, 419, 419, 421, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    419, 419, 419, 419, 419, 422, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 419, 419, 419, 419, 419, 419, 420, 419, 420, 419, 419, 419, 421, 421, 419, 419, 419, 419, 419, 419, 419, 423,
    419, 419, 419, 419, 419, 424, 419, 419, 419, 419, 419, 419, 419, 419, 419, 422, 419, 419, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 419, 419, 419, 419, 419, 423, 419, 419, 419, 419, 419, 419,
    424, 419, 419, 419, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 419, 419, 419, 419, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 419,
    419, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 422, 422, 419, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422,
    422, 422, 422, 422, 422, 419, 419, 419, 419, 422, 422, 422, 422, 422, 422, 422, 422, 422, 422, 419, 419, 419, 419, 422,
    422, 422, 422, 422, 422, 419, 419, 419, 419, 422, 422, 422, 419, 419, 419, 419, 422, 419, 419, 419, 422, 419, 419, 419,
    419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 419, 0, 419, 419, 419, 419, 419,
};

constexpr std::array<std::uint8_t, 73> SCANNER_META = {
    0, 1, 1, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 4, 4, 1, 1, 1, 1, 1,
    1, 1, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 1, 1, 1, 1, 4, 4, 4,
    4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 1, 1, 1,
    1,
};

constexpr std::array<std::int32_t, 128> SCANNER_END_OF_LINE_RULES = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 0, 0, 1, 0, 0, 0,
};
}

FlexTables const& Scanner::tables() {
    static constexpr FlexTables TABLES = {
        .equivalence_classes = SCANNER_EQUIVALENCE_CLASSES.data(),
        .accept = SCANNER_ACCEPT.data(),
        .base = SCANNER_BASE.data(),
        .check = SCANNER_CHECK.data(),
        .next = SCANNER_NEXT.data(),
        .default_state = SCANNER_DEFAULT_STATE.data(),
        .meta = SCANNER_META.data(),
        .rule_can_match_end_of_line = SCANNER_END_OF_LINE_RULES.data(),
        .jam_state = 419,
        .first_template_state = 420,
        .end_of_buffer_action = 128,
    };
    return TABLES;
}
}
