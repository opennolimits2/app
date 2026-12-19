#pragma once

#include "engine/nlvm/nlvm_import_statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ParserLocation {
    std::int32_t first_line = 0;
    std::int32_t first_column = 0;
    std::int32_t last_line = 0;
    std::int32_t last_column = 0;

    SourceLocation source_location() const;
};
}
