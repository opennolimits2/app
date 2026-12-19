#include "engine/preprocessor/preprocessor_internal.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::preprocessor {

void tokens_to_text(TokenList const& tokens, std::string& text) {
    text.clear();
    for (auto const& token : tokens) {
        switch (token.type) {
        case TokenType::identifier:
        case TokenType::text:
        case TokenType::string_literal:
        case TokenType::character_literal:
            text.append(token.text);
            break;
        case TokenType::whitespace:
            if (token.text.empty()) {
                text.push_back(' ');
            } else {
                text.append(token.text);
            }
            break;
        case TokenType::open_parenthesis:
            text.push_back('(');
            break;
        case TokenType::close_parenthesis:
            text.push_back(')');
            break;
        case TokenType::comma:
            text.push_back(',');
            break;
        case TokenType::stringize:
            text.push_back('#');
            break;
        case TokenType::concatenate:
            text.append("##");
            break;
        default:
            log_at_level(LogLevel::error)("Unknown token type: %d\n", static_cast<int>(token.type));
            break;
        }
    }
}

void append_token_text(std::string& text, Token const& token) {
    auto const code = static_cast<std::uint32_t>(token.type);
    ASSERT(code - 1 <= 9);
    switch (token.type) {
    case TokenType::whitespace:
        text.append(token.text.empty() ? " " : token.text.c_str());
        break;
    case TokenType::open_parenthesis:
        text.push_back('(');
        break;
    case TokenType::close_parenthesis:
        text.push_back(')');
        break;
    case TokenType::comma:
        text.push_back(',');
        break;
    case TokenType::stringize:
        text.push_back('#');
        break;
    case TokenType::concatenate:
        text.append("##");
        break;
    default:
        text.append(token.text.c_str());
        break;
    }
}

void erase_token(TokenList& tokens, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, tokens.size());
    tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(index));
}

void trim_leading_whitespace(TokenList& tokens) {
    while (!tokens.empty() && tokens.front().type == TokenType::whitespace) {
        tokens.erase(tokens.begin());
    }
}

void trim_trailing_whitespace(TokenList& tokens) {
    while (!tokens.empty() && tokens.back().type == TokenType::whitespace) {
        tokens.pop_back();
    }
}

bool paste_tokens(TokenList& left, TokenList const& right) {
    if (left.size() <= 1 || left.back().type != TokenType::concatenate || left[left.size() - 2].type != TokenType::identifier) {
        return false;
    }
    left.pop_back();
    std::string text;
    tokens_to_text(right, text);
    left.back().text.append(text);
    return true;
}

}
