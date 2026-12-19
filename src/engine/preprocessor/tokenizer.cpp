#include "engine/preprocessor/tokenizer.hpp"

#include "engine/preprocessor/preprocessor_internal.hpp"
#include "engine/string_tools.hpp"

#include <cstdint>
#include <string>

namespace engine::preprocessor {
namespace {
constexpr std::uint8_t END_OF_TEXT = 0;

constexpr std::int32_t MINIMUM_COMMENT_LINE = 2;
}

Tokenizer& Tokenizer::fail(SourceEntry const& source, char const* message) {
    type = LexType::error;
    text.assign(message);
    line = source.line;
    return *this;
}

Tokenizer& Tokenizer::finish_comment_line(std::int32_t line) {
    type = LexType::newline;
    this->line = std::max(line, MINIMUM_COMMENT_LINE) - 1;
    return *this;
}

Tokenizer& Tokenizer::next(SourceEntry& source) {
    type = LexType::none;
    if (finished) {
        type = LexType::end;
        return *this;
    }
    for (;;) {
        std::uint8_t code = END_OF_TEXT;
        if (source.position == source.length) {
            finished = true;
        } else {
            code = static_cast<std::uint8_t>(source.buffer[source.position]);
            ++source.position;
            if (code == UINT8_MAX) {
                finished = true;
                code = END_OF_TEXT;
            } else if (code == '\r') {
                continue;
            } else if (code == '\n') {
                ++source.line;
            }
        }
        line = source.line;
        switch (state) {
        case LexState::normal:
            switch (code) {
            case END_OF_TEXT:
                type = LexType::end;
                return *this;
            case '\n':
                type = LexType::newline;
                return *this;
            case '"':
                state = LexState::string_literal;
                text.assign(1, '"');
                break;
            case '\'':
                state = LexState::character_literal;
                text.assign(1, '\'');
                break;
            case '/':
                state = LexState::after_slash;
                break;
            default:
                if (is_identifier_character(static_cast<char>(code), true)) {
                    text.assign(1, static_cast<char>(code));
                    state = LexState::identifier;
                } else if (code != '#') {
                    type = LexType::character;
                    character = code;
                    line = source.line;
                    return *this;
                } else {
                    state = LexState::after_hash;
                }
                break;
            }
            break;
        case LexState::after_slash:
            if (code == '*') {
                state = LexState::block_comment;
            } else if (code == '/') {
                state = LexState::line_comment;
            } else {
                type = LexType::character;
                character = '/';
                source.unget(static_cast<char>(code));
                line = source.line;
                state = LexState::normal;
                return *this;
            }
            break;
        case LexState::line_comment:
            if (code == END_OF_TEXT) {
                type = LexType::end;
                return *this;
            }
            if (code == '\n') {
                state = LexState::normal;
                return finish_comment_line(line);
            }
            break;
        case LexState::block_comment:
            if (code == '*') {
                state = LexState::block_comment_star;
            } else if (code == END_OF_TEXT) {
                return fail(source, "File ends in multi-line comment");
            } else if (code == '\n') {
                return finish_comment_line(line);
            }
            break;
        case LexState::block_comment_star:
            if (code == END_OF_TEXT) {
                return fail(source, "File ends in multi-line comment");
            }
            if (code == '/') {
                type = LexType::character;
                character = ' ';
                line = source.line;
                state = LexState::normal;
                return *this;
            }
            state = LexState::block_comment;
            break;
        case LexState::string_literal:
            if (code == '\\') {
                state = LexState::string_escape;
            } else if (code == END_OF_TEXT) {
                return fail(source, "File ends in string literal");
            } else if (code == '\n') {
                return fail(source, "Line feed in string literal");
            } else if (code == '"') {
                type = LexType::string_literal;
                text.push_back('"');
                line = source.line;
                state = LexState::normal;
                return *this;
            } else {
                text.push_back(static_cast<char>(code));
            }
            break;
        case LexState::string_escape:
            if (code == '\n') {
                state = LexState::string_literal;
            } else if (code == '\\') {
                text.push_back('\\');
                state = LexState::string_literal;
            } else if (code == 'n') {
                text.push_back('\n');
                state = LexState::string_literal;
            } else if (code == 't') {
                text.push_back('\t');
                state = LexState::string_literal;
            } else if (code == END_OF_TEXT) {
                return fail(source, "File ends in string literal");
            } else {
                return fail(source, "Unknown character after quoted string literal");
            }
            break;
        case LexState::character_literal:
            if (code == '\\') {
                state = LexState::character_escape;
            } else if (code == END_OF_TEXT) {
                return fail(source, "File ends in char literal");
            } else if (code == '\'') {
                text.push_back('\'');
                type = LexType::character_literal;
                state = LexState::normal;
                return *this;
            } else {
                text.push_back(static_cast<char>(code));
            }
            break;
        case LexState::character_escape:
            if (code == '\'') {
                text.push_back('\'');
                state = LexState::character_literal;
            } else if (code == 'n') {
                text.push_back('\n');
                state = LexState::character_literal;
            } else if (code == 't') {
                text.push_back('\t');
                state = LexState::character_literal;
            } else if (code == END_OF_TEXT) {
                return fail(source, "File ends in char literal");
            } else if (code == '\n') {
                type = LexType::error;
                text.assign("Line ends in quoted char literal");
                line = source.line - 1;
                return *this;
            } else {
                return fail(source, "Unknown character after quoted char literal");
            }
            break;
        case LexState::identifier:
            if (is_identifier_character(static_cast<char>(code), false)) {
                text.push_back(static_cast<char>(code));
                break;
            }
            if (code != END_OF_TEXT) {
                source.unget(static_cast<char>(code));
                state = LexState::normal;
                line = source.line;
            }
            type = LexType::identifier;
            return *this;
        case LexState::after_hash:
            if (code != END_OF_TEXT) {
                if (code == '#') {
                    state = LexState::normal;
                    type = LexType::concatenate;
                    return *this;
                }
                state = LexState::normal;
                source.unget(static_cast<char>(code));
                line = source.line;
            }
            type = LexType::stringize;
            return *this;
        default:
            return fail(source, "LexTokenizer::getNext invalid state");
        }
    }
}
}
