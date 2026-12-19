#include "engine/shader_defines.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
namespace {
enum class TokenizerState : std::uint8_t {
    start,
    whitespace,
    identifier,
    text,
    hash,
};
}

bool ShaderDefineValue::is_whitespace(unsigned char code) {
    return code <= 0x20;
}

bool ShaderDefineValue::last_token_is(ShaderDefineTokenType type) const {
    return !tokens.empty() && tokens.back().type == type;
}

void ShaderDefineValue::push_token(ShaderDefineTokenType type) {
    tokens.emplace_back().type = type;
}

void ShaderDefineValue::push_text_token(ShaderDefineTokenType type, std::string const& text) {
    auto& token = tokens.emplace_back();
    token.type = type;
    token.text = text;
}

void ShaderDefineValue::flush_text(std::string const& current) {
    if (last_token_is(ShaderDefineTokenType::text)) {
        tokens.back().text.append(current.data(), current.size());
        return;
    }
    push_text_token(ShaderDefineTokenType::text, current);
}

void ShaderDefineValue::restart(std::string& current, char character) {
    current.clear();
    current.push_back(character);
}

void ShaderDefineValue::tokenize(char const* text) {
    tokens.clear();
    std::string current;
    auto state = TokenizerState::start;
    for (auto const* cursor = text; *cursor != 0;) {
        auto const character = *cursor;
        auto const code = static_cast<unsigned char>(character);
        auto consumed = true;
        switch (state) {
        case TokenizerState::whitespace:
            if (!is_whitespace(code)) {
                state = TokenizerState::start;
                consumed = false;
            }
            break;
        case TokenizerState::identifier:
            if (is_identifier_character(character, false)) {
                current.push_back(character);
            } else {
                push_text_token(ShaderDefineTokenType::identifier, current);
                current.clear();
                state = TokenizerState::start;
                consumed = false;
            }
            break;
        case TokenizerState::text:
            if (!is_whitespace(code) && !is_identifier_character(character, true) && code != '"' && code != '#' && code != '\'' && code != '(' &&
                code != ')' && code != ',') {
                current.push_back(character);
            } else {
                flush_text(current);
                state = TokenizerState::start;
                consumed = false;
            }
            break;
        case TokenizerState::hash:
            if (character == '#') {
                push_token(ShaderDefineTokenType::concatenate);
            } else {
                push_token(ShaderDefineTokenType::stringize);
                consumed = false;
            }
            state = TokenizerState::start;
            break;
        case TokenizerState::start:
            if (is_whitespace(code)) {
                if (!last_token_is(ShaderDefineTokenType::whitespace)) {
                    push_token(ShaderDefineTokenType::whitespace);
                }
                state = TokenizerState::whitespace;
            } else if (is_identifier_character(character, true)) {
                restart(current, character);
                state = TokenizerState::identifier;
            } else {
                switch (character) {
                case '"':
                    log_at_level(LogLevel::error)("parse not implemented start of string literal\n");
                    return;
                case '\'':
                    log_at_level(LogLevel::error)("parse not implemented start of char literal\n");
                    return;
                case '#':
                    state = TokenizerState::hash;
                    break;
                case '(':
                    push_token(ShaderDefineTokenType::open_parenthesis);
                    break;
                case ')':
                    push_token(ShaderDefineTokenType::close_parenthesis);
                    break;
                case ',':
                    push_token(ShaderDefineTokenType::comma);
                    break;
                default:
                    restart(current, character);
                    state = TokenizerState::text;
                    break;
                }
            }
            break;
        }
        if (consumed) {
            ++cursor;
        }
    }
    switch (state) {
    case TokenizerState::hash:
        push_token(ShaderDefineTokenType::stringize);
        return;
    case TokenizerState::text:
        if (!current.empty()) {
            flush_text(current);
        }
        return;
    case TokenizerState::identifier:
        if (!current.empty()) {
            push_text_token(ShaderDefineTokenType::identifier, current);
        }
        return;
    case TokenizerState::start:
    case TokenizerState::whitespace:
        return;
    }
}

ShaderDefineValue& ShaderDefineValue::cleared() {
    tokens.clear();
    names.clear();
    function_like = false;
    return *this;
}

bool ShaderDefineValue::same_value(ShaderDefineValue const& other) const {
    if (function_like != other.function_like || names != other.names || tokens.size() != other.tokens.size()) {
        return false;
    }
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        auto const& first = tokens[index];
        auto const& second = other.tokens[index];
        if (first.type != second.type) {
            return false;
        }
        auto const code = static_cast<std::uint32_t>(first.type);
        if (code - 1 < 4 && first.text != second.text) {
            return false;
        }
    }
    return true;
}

std::string ShaderDefineValue::text() const {
    constexpr std::uint32_t TOKEN_TYPE_COUNT = 10;
    std::string result;
    for (auto const& token : tokens) {
        ASSERT(static_cast<std::uint32_t>(token.type) - 1 < TOKEN_TYPE_COUNT);
        switch (token.type) {
        case ShaderDefineTokenType::whitespace:
            result.append(" ");
            break;
        case ShaderDefineTokenType::open_parenthesis:
            result.append("(");
            break;
        case ShaderDefineTokenType::close_parenthesis:
            result.append(")");
            break;
        case ShaderDefineTokenType::comma:
            result.append(",");
            break;
        case ShaderDefineTokenType::stringize:
            result.append("#");
            break;
        case ShaderDefineTokenType::concatenate:
            result.append("##");
            break;
        default:
            result.append(token.text.c_str());
            break;
        }
    }
    return result;
}
}
