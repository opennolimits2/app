#pragma once

#include "engine/preprocessor/preprocessor_internal.hpp"
#include "engine/preprocessor/source_entry.hpp"

#include <cstdint>
#include <string>

namespace engine::preprocessor {
struct Tokenizer {
    std::string text;
    std::int32_t line = 0;
    LexType type = LexType::none;
    std::uint8_t character = 0;
    LexState state = LexState::normal;
    bool finished = false;

    Tokenizer& next(SourceEntry& source);
    Tokenizer& finish_comment_line(std::int32_t line);
    Tokenizer& fail(SourceEntry const& source, char const* message);
};
}
