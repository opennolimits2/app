#include "engine/preprocessor/block_reader.hpp"

#include "engine/preprocessor/preprocessor_internal.hpp"
#include "engine/preprocessor/tokenizer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::preprocessor {
bool BlockReader::is_directive_line() const {
    auto const& tokens = pending.tokens;
    auto const count = tokens.size();
    if (count == 0) {
        return false;
    }
    std::size_t index = 0;
    if (tokens[0].type == TokenType::stringize) {
        if (count <= 1) {
            return false;
        }
        index = 1;
    } else if (tokens[0].type == TokenType::whitespace) {
        if (tokens[0].text.find('\n') != std::string::npos || count <= 1 || tokens[1].type != TokenType::stringize) {
            return false;
        }
        index = 2;
        if (index >= count) {
            return false;
        }
    } else {
        return false;
    }
    auto const& candidate = tokens[index];
    if (candidate.type == TokenType::identifier) {
        return true;
    }
    if (candidate.type != TokenType::whitespace || candidate.text.find('\n') != std::string::npos) {
        return false;
    }
    return index + 1 < count && tokens[index + 1].type == TokenType::identifier;
}

Block* BlockReader::finish_line() {
    if (is_directive_line()) {
        pending.directive = true;
        if (ready.tokens.empty()) {
            if (!exhausted) {
                state = BlockReaderState::pending_delivered;
            } else {
                pending.last = true;
            }
            return &pending;
        }
        state = BlockReaderState::pending_queued;
        if (exhausted) {
            pending.last = true;
        }
        return &ready;
    }
    ready.tokens.insert(ready.tokens.end(), pending.tokens.begin(), pending.tokens.end());
    pending.tokens.clear();
    pending.directive = false;
    if (exhausted) {
        ready.last = true;
        return &ready;
    }
    return nullptr;
}

Block& BlockReader::fail(Tokenizer const& lexed, std::string const& message) {
    ready.tokens.clear();
    ready.last = false;
    ready.directive = false;
    ready.line = 0;
    ready.error_text.clear();
    ready.error = true;
    ready.line = lexed.line;
    ready.error_text = message;
    return ready;
}

Block& BlockReader::next(Tokenizer& tokenizer, SourceEntry& source) {
    ready.tokens.clear();
    ready.last = false;
    ready.directive = false;
    ready.line = 0;
    ready.error_text.clear();
    if (state == BlockReaderState::pending_queued) {
        state = BlockReaderState::pending_delivered;
        return pending;
    }
    if (state == BlockReaderState::pending_delivered) {
        pending.tokens.clear();
        pending.directive = false;
        state = BlockReaderState::idle;
    }
    if (exhausted) {
        ready.last = true;
        return ready;
    }
    auto push = [&](TokenType type, std::int32_t line) -> Token& {
        auto& token = pending.tokens.emplace_back();
        token.type = type;
        token.line = line;
        return token;
    };
    auto push_merged = [&](TokenType type, std::int32_t line) -> Token& {
        if (pending.tokens.empty() || pending.tokens.back().type != type) {
            push(type, line);
        }
        return pending.tokens.back();
    };
    for (;;) {
        auto const& lexed = tokenizer.next(source);
        switch (lexed.type) {
        case LexType::end:
            exhausted = true;
            if (auto* finished = finish_line()) {
                return *finished;
            }
            break;
        case LexType::error:
            return fail(lexed, lexed.text);
        case LexType::character: {
            auto const code = lexed.character;
            if (code < 0x21) {
                push_merged(TokenType::whitespace, lexed.line).text.push_back(static_cast<char>(code));
            } else if (code == ',') {
                push(TokenType::comma, lexed.line);
            } else if (code == ')') {
                push(TokenType::close_parenthesis, lexed.line);
            } else if (code == '(') {
                push(TokenType::open_parenthesis, lexed.line);
            } else {
                push_merged(TokenType::text, lexed.line).text.push_back(static_cast<char>(code));
            }
            break;
        }
        case LexType::stringize:
            push(TokenType::stringize, lexed.line);
            break;
        case LexType::concatenate:
            push(TokenType::concatenate, lexed.line);
            break;
        case LexType::newline:
            push_merged(TokenType::whitespace, lexed.line).text.push_back('\n');
            if (auto* finished = finish_line()) {
                return *finished;
            }
            break;
        case LexType::identifier:
            push(TokenType::identifier, lexed.line).text = lexed.text;
            break;
        case LexType::string_literal:
            push(TokenType::string_literal, lexed.line).text = lexed.text;
            break;
        case LexType::character_literal:
            push(TokenType::character_literal, lexed.line).text = lexed.text;
            break;
        default:
            return fail(lexed, "Unknown lex token type: " + std::to_string(static_cast<int>(lexed.type)));
        }
    }
}
}
