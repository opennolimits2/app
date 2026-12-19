#pragma once

#include "engine/preprocessor/source_entry.hpp"
#include "engine/preprocessor/preprocessor.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::preprocessor {

enum class LexType {
    none,
    end,
    error,
    character,
    stringize,
    concatenate,
    newline,
    identifier,
    string_literal,
    character_literal,
};

enum class LexState {
    normal,
    after_slash,
    line_comment,
    block_comment,
    block_comment_star,
    string_literal,
    string_escape,
    character_literal,
    character_escape,
    identifier,
    after_hash,
};

struct Block {
    TokenList tokens;
    bool error = false;
    bool last = false;
    bool directive = false;
    std::int32_t line = 0;
    std::string error_text;
};

enum class BlockReaderState {
    idle,
    pending_delivered,
    pending_queued,
};

void append_token_text(std::string& text, Token const& token);
void erase_token(TokenList& tokens, std::size_t index);
void trim_leading_whitespace(TokenList& tokens);
void trim_trailing_whitespace(TokenList& tokens);
bool paste_tokens(TokenList& left, TokenList const& right);

}
