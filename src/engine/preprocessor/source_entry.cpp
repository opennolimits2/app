#include "engine/preprocessor/source_entry.hpp"

#include "engine/allege.hpp"
#include "engine/preprocessor/preprocessor_internal.hpp"

#include <string>

namespace engine::preprocessor {
void SourceEntry::unget(char character) {
    ASSERT(position != 0);
    --position;
    buffer[position] = character;
    if (character == '\n' && line > 1) {
        --line;
    }
}
}
