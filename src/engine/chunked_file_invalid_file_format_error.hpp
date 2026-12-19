#pragma once

#include "engine/error_object.hpp"

namespace engine {
struct ChunkedFileInvalidFileFormatError : ErrorObject {
    explicit ChunkedFileInvalidFileFormatError(char const* message);
};
}
