#pragma once

#include "engine/preprocessor/preprocessor_internal.hpp"
#include "engine/preprocessor/source_entry.hpp"
#include "engine/preprocessor/tokenizer.hpp"

#include <cstdint>
#include <string>

namespace engine::preprocessor {
struct BlockReader {
    BlockReaderState state = BlockReaderState::idle;
    bool exhausted = false;
    Block pending;
    Block ready;

    Block& next(Tokenizer& tokenizer, SourceEntry& source);
    Block* finish_line();
    bool is_directive_line() const;
    Block& fail(Tokenizer const& lexed, std::string const& message);
};
}
