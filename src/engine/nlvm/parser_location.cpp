#include "engine/nlvm/parser_location.hpp"

#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
SourceLocation ParserLocation::source_location() const {
    return {.line = first_line, .column = first_column};
}
}
